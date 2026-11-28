"""Check layered evidence, exact restoration, corruption refusal and output preservation."""
import argparse
import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts'))
import evidence_archive as archive
import evidence_catalog as direct


def controls():
    spec = importlib.util.spec_from_file_location('independent_evidence_catalog', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    result = {'schema': 'teaql.cpp.evidence_catalog_controls.v1', 'complete': False,
              'optimized': bool(sys.flags.optimize), 'positive_checks': 0, 'refusals': 0,
              'cli_successes': 0, 'cli_refusals': 0, 'whole_goal_complete': False}

    def reject(action):
        try:
            action()
        except (ValueError, OSError, KeyError, TypeError):
            result['refusals'] += 1
        else:
            raise RuntimeError('Invalid layered evidence or output replacement was admitted')

    with tempfile.TemporaryDirectory(prefix='teaql_evidence_catalog_controls_') as temporary:
        owned = Path(temporary)
        first, second = owned / 'first_source', owned / 'second_source'
        first.mkdir()
        second.mkdir()
        old = {'record.json': b'{"before":true}\n', 'binary': bytes(range(256)),
               'empty': b'', 'unicode': 'unchanged \u00e9\u2028'.encode()}
        new = {'record.json': b'{"after":false}\n', 'nested/added': b'a new exact file\0'}
        for root, files in [(first, old), (second, new)]:
            for name, body in files.items():
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(body)
        snapshots = [owned / 'snapshot_1', owned / 'snapshot_2']
        archive.pack(first, snapshots[0], chunk_bytes=31)
        archive.pack(second, snapshots[1], chunk_bytes=31)
        catalog = owned / 'catalog.json'
        expected = old | new
        value = direct.create(snapshots, 'measurements/fixture', catalog)
        for index, module in enumerate([direct, imported]):
            module.verify(catalog)
            restored = owned / ('restored_' + str(index))
            module.restore(catalog, restored)
            archive.require({str(p.relative_to(restored)): p.read_bytes() for p in restored.rglob('*')
                             if p.is_file()} == expected, 'Restore every selected byte and preserve old files')
            root = owned / ('repository_' + str(index))
            root.mkdir()
            module.prepare(catalog, root)
            (root / 'unrelated').write_bytes(b'preserve me')
            module.prepare(catalog, root)
            archive.require((root / 'unrelated').read_bytes() == b'preserve me', 'Preserve unrelated files')
            result['positive_checks'] += 4
            reject(lambda: module.restore(catalog, restored))
            reject(lambda: module.create(snapshots, 'measurements/fixture', catalog))
            changed = root / 'measurements/fixture/record.json'
            changed.write_bytes(b'locally edited')
            reject(lambda: module.prepare(catalog, root))
            archive.require(changed.read_bytes() == b'locally edited', 'Keep edited evidence untouched')
            changed.unlink()
            reject(lambda: module.prepare(catalog, root))
            archive.require(not changed.exists(), 'Do not merge into an incomplete existing tree')
            bad_file = owned / ('bad_' + str(index) + '.json')
            mutations = [
                lambda x: x.update(schema='unqualified'),
                lambda x: x.update(logical_prefix='../outside'),
                lambda x: x.update(logical_prefix='/outside'),
                lambda x: x['files'].pop(),
                lambda x: x['files'].append(copy.deepcopy(x['files'][0])),
                lambda x: x['files'].reverse(),
                lambda x: x['files'][0].update(bytes=True),
                lambda x: x['files'][0].update(snapshot=True),
                lambda x: x['files'][0].update(snapshot=99),
                lambda x: x['files'][0].update(sha256='0' * 64),
                lambda x: x['files'][0].update(path='../outside'),
                lambda x: x['snapshots'].append(copy.deepcopy(x['snapshots'][0])),
                lambda x: x['snapshots'][0].update(manifest_sha256='0' * 64),
                lambda x: x['snapshots'][0].update(path='../outside'),
                lambda x: x.update(unqualified_extra=True),
            ]
            for mutate in mutations:
                bad = copy.deepcopy(value)
                mutate(bad)
                bad_file.write_text(json.dumps(bad))
                reject(lambda: module.load(bad_file))
            bad_file.write_text(catalog.read_text().replace('"schema":', '"schema": "duplicate", "schema":', 1))
            reject(lambda: module.load(bad_file))
            link = owned / ('catalog_alias_' + str(index))
            link.symlink_to(catalog)
            reject(lambda: module.load(link))
            link.unlink()
            overlap = copy.deepcopy(value)
            overlap['logical_prefix'] = 'snapshot_1/new_parent/new_output'
            bad_file.write_text(json.dumps(overlap))
            members = {str(p.relative_to(snapshots[0])) for p in snapshots[0].rglob('*')}
            reject(lambda: module.prepare(bad_file, owned))
            archive.require(members == {str(p.relative_to(snapshots[0])) for p in snapshots[0].rglob('*')},
                            'Refuse source overlap before creating any parent directories')
            link = owned / ('snapshot_alias_' + str(index))
            link.symlink_to(snapshots[0], target_is_directory=True)
            reject(lambda: module.create([link], 'fixture', owned / ('alias_output_' + str(index))))
            link.unlink()
        # Real payload corruption must fail verification and restoration before publication.
        payload = next((snapshots[1] / 'objects').glob('*.gz'))
        original = payload.read_bytes()
        payload.write_bytes(original[:-1])
        for index, module in enumerate([direct, imported]):
            reject(lambda: module.verify(catalog))
            missing = owned / ('corrupt_output_' + str(index))
            reject(lambda: module.restore(catalog, missing))
            archive.require(not missing.exists(), 'A corrupt restoration must not publish an output tree')
        payload.write_bytes(original)
        archive.require(not list(owned.glob('.teaql_catalog_*')), 'Remove disposable catalog staging directories')
        base = [sys.executable, '-B'] + (['-O'] if sys.flags.optimize else []) + [str(Path(direct.__file__))]
        commands = [
            (['verify', '--catalog', str(catalog)], True),
            (['restore', '--catalog', str(catalog), '--output', str(owned / 'cli_output')], True),
            (['restore', '--catalog', str(catalog), '--output', str(owned / 'cli_output')], False),
            (['create', '--snapshot', str(snapshots[0]), '--logical-prefix', '../outside',
              '--output', str(owned / 'bad_cli_catalog')], False),
        ]
        for arguments, success in commands:
            child = subprocess.run(base + arguments, capture_output=True, text=True)
            archive.require((child.returncode == 0) is success, 'The actual catalog CLI decision differs')
            result['cli_successes' if success else 'cli_refusals'] += 1
        result['owned_bytes_removed'] = sum(p.stat().st_size for p in owned.rglob('*') if p.is_file())
        result['source_sha256'] = {name: archive.file_digest(ROOT / name) for name in [
            'scripts/evidence_catalog.py', 'scripts/evidence_archive.py',
            'tests/migration_8_2_0/check_evidence_catalog.py']}
    result.update(complete=True, owned_directory_removed=not owned.exists(),
                  source_sha256={str(Path(p).relative_to(ROOT)): archive.file_digest(Path(p)) for p in
                                 [direct.__file__, archive.__file__, __file__]})
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--record', type=Path, required=True)
    args = parser.parse_args()
    archive.require(not args.record.exists(), 'Preserve previous catalog controls')
    value = controls()
    args.record.write_text(json.dumps(value, indent=2) + '\n')
    print(json.dumps({k: value[k] for k in ['complete', 'optimized', 'positive_checks',
                                           'refusals', 'cli_successes', 'cli_refusals']}))


if __name__ == '__main__':
    main()
