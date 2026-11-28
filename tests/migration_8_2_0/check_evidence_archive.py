"""Qualify byte-exact evidence archives and corruption refusals in both Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / 'scripts/evidence_archive.py'


def imported(name):
    spec = importlib.util.spec_from_file_location(name, SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main():
    gate = imported('evidence_archive_controls')
    gate.require(not sys.argv[1:], 'Run all evidence archive controls')
    positives = rejected = 0

    def reject(action):
        nonlocal rejected
        try:
            action()
        except (ValueError, OSError, EOFError, KeyError, TypeError):
            rejected += 1
        else:
            raise ValueError('An invalid evidence archive was accepted')

    with tempfile.TemporaryDirectory(prefix='teaql_evidence_archive_controls_') as directory:
        owned = Path(directory)
        source = owned / 'source'
        source.mkdir()
        payload = b'A' * 2048 + b'\x00\xff'
        (source / 'binary.bin').write_bytes(payload)
        (source / 'duplicate.bin').write_bytes(payload)
        (source / 'empty.bin').write_bytes(b'')
        (source / 'unicode.json').write_bytes('{"x":"café ☕","path":"/old/checkout","values":[true,1,1.0,null]}\n'.encode())
        (source / 'excluded.log').write_bytes(b'An explicitly excluded live log.\n')
        archive = owned / 'archive'
        manifest = gate.pack(source, archive, ['excluded.log'], chunk_bytes=1024)
        gate.require(len(manifest['files']) == 4 and len(manifest['objects']) == 3,
                     'Retain four files and deduplicate repeated chunks')
        gate.verify(archive)
        positives += 2
        relocated = owned / 'other_checkout'
        archive.rename(relocated)
        restored = owned / 'restored'
        gate.restore(relocated, restored)
        gate.require({p.name: p.read_bytes() for p in restored.iterdir()}
                     == {p.name: p.read_bytes() for p in source.iterdir() if p.name != 'excluded.log'},
                     'Reconstruct complete binary/Unicode/empty data after relocation')
        positives += 1
        reject(lambda: gate.restore(relocated, restored))
        reject(lambda: gate.pack(source, relocated))
        reject(lambda: gate.pack(source, source / 'inside'))
        (owned / 'alias_parent').mkdir()
        reject(lambda: gate.pack(source, owned / 'alias_parent/../source/inside'))
        reject(lambda: gate.pack(source, owned / 'duplicate_exclusion', ['excluded.log', 'excluded.log']))
        reject(lambda: gate.pack(source, owned / 'bad_chunk', chunk_bytes=True))
        first = manifest['files'][0]
        key = next(iter(manifest['objects']))
        for module in [gate, imported('second_evidence_archive_controls')]:
            module.validate_manifest(copy.deepcopy(manifest))
            positives += 1
            mutations = [
                lambda v: v.update(schema='unknown'),
                lambda v: v.update(chunk_bytes=True),
                lambda v: v.update(chunk_bytes=module.MAX_CHUNK + 1),
                lambda v: v['files'].append(copy.deepcopy(v['files'][0])),
                lambda v: v['files'][0].update(bytes=True),
                lambda v: v['files'][0].update(sha256=True),
                lambda v: v['files'][0]['chunks'][0].update(bytes=True),
                lambda v: v['objects'].pop(key),
                lambda v: v['objects'].update({'0' * 64: copy.deepcopy(v['objects'][key])}),
                lambda v: v['objects'][key].update(raw_bytes=0),
                lambda v: v['objects'][key].update(compressed_bytes=True),
                lambda v: v['objects'][key].update(compressed_sha256='bad'),
                lambda v: v.update(excluded_paths=[first['path']]),
                lambda v: v.update(excluded_paths=['x', 'x']),
                lambda v: v.update(unrecognized=True),
            ]
            for name in ['../outside', '/absolute', 'a//b', './name', 'a/../b', 'C:/drive', 'a\\b', 'a\0b']:
                mutations.append(lambda v, name=name: v['files'][0].update(path=name))
            for mutate in mutations:
                invalid = copy.deepcopy(manifest)
                mutate(invalid)
                reject(lambda: module.validate_manifest(invalid))
            reject(lambda: module.strict_json('{"duplicate":1,"duplicate":2}'))
            reject(lambda: module.strict_json('{"number":NaN}'))
        bad = owned / 'corrupt'
        shutil.copytree(relocated, bad)
        object_path = bad / 'objects' / (key + '.gz')
        original = object_path.read_bytes()
        object_path.write_bytes(original[:-1])
        reject(lambda: gate.verify(bad))
        object_path.write_bytes(original)
        invalid = copy.deepcopy(manifest)
        invalid['files'][0]['sha256'] = '0' * 64
        (bad / 'manifest.json').write_text(json.dumps(invalid))
        reject(lambda: gate.restore(bad, owned / 'failed_restore'))
        gate.require(not (owned / 'failed_restore').exists(), 'Clean incomplete restoration')
        (bad / 'manifest.json').write_text(json.dumps(manifest))
        (bad / 'objects/extra.gz').write_bytes(b'extra')
        reject(lambda: gate.verify(bad))
        (bad / 'objects/extra.gz').unlink()
        object_path.unlink()
        object_path.symlink_to(relocated / 'objects' / (key + '.gz'))
        reject(lambda: gate.verify(bad))
        args = [sys.executable, *(['-O'] if sys.flags.optimize else []), '-B', str(SCRIPT)]
        for command in [
            ['pack', '--source', str(source), '--output', str(owned / 'cli_archive'),
             '--exclude-path', 'excluded.log', '--chunk-bytes', '1024'],
            ['verify', '--archive', str(owned / 'cli_archive')],
            ['restore', '--archive', str(owned / 'cli_archive'), '--output', str(owned / 'cli_restore')],
        ]:
            result = subprocess.run(args + command, capture_output=True, text=True, timeout=60, check=False)
            gate.require(result.returncode == 0, 'Valid archive CLI failed: ' + result.stderr)
            positives += 1
        for command in [
            ['pack', '--source', str(source), '--output', str(owned / 'cli_archive')],
            ['verify', '--archive', str(bad)],
            ['restore', '--archive', str(relocated), '--output', str(restored)],
        ]:
            result = subprocess.run(args + command, capture_output=True, text=True, timeout=60, check=False)
            gate.require(result.returncode != 0, 'Invalid archive CLI succeeded')
            rejected += 1
    gate.require(not owned.exists(), 'Remove all owned test outputs')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), positives=positives,
                         refusals=rejected, direct_and_imported=True, owned_directory_removed=True)))


if __name__ == '__main__':
    main()
