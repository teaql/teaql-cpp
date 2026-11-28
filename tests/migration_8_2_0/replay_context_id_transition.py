"""Reconstruct the canonical creation correction and current M1 evidence transition."""
import base64
import gzip
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import m1_exit_inputs as c

B = c.BASE
PARENT = c.PARENT
PREIMAGES = c.PREIMAGES
FREEZE = B / 'context_id_source_freeze.json'
RECEIPT = B / 'context_id_source_transition.json'
PATCH = B / 'context_id.patch.gz'
CREATION = 'teaql_runtime/include/teaql/runtime/entity_query.hpp'
OLD = b'''        constexpr auto id_entity_name = [] {
            if constexpr (requires { T::ID_SPACE_ENTITY_NAME; }) {
                return T::ID_SPACE_ENTITY_NAME;
            } else {
                return T::ENTITY_NAME;
            }
        }();
        auto id = user_context.next_id(id_entity_name);'''
NEW = b'        auto id = user_context.next_id(T::ENTITY_NAME);'


def validate_production(before, after):
    c.require(before.keys() == after.keys(), 'Production inventory changed')
    changed = [name for name in before if before[name] != after[name]]
    c.require(changed == [CREATION], 'Unexpected production changes')
    c.require(before[CREATION].count(OLD) == 1 and before[CREATION].replace(OLD, NEW, 1) == after[CREATION],
              'Production differs from the exact canonical creation correction')


def relative(path):
    return str(path.relative_to(c.ROOT))


def additions():
    names = [
        'docs/parity/v8_2_0/m1_exit_plan.md', 'docs/parity/v8_2_0/m1_context_id_plan.md',
        'docs/parity/v8_2_0/m1_foundation_audit.md', 'docs/parity/v8_2_0/m1_context_id_checkpoint.md',
        'tests/migration_8_2_0/m1_exit_inputs.py', 'tests/migration_8_2_0/context_id_contract.py',
        'tests/migration_8_2_0/context_id_qualification.py', 'tests/migration_8_2_0/run_context_id_original.py',
        'tests/migration_8_2_0/model_json_qualification.py', 'tests/migration_8_2_0/record_m1_native.py',
        'tests/migration_8_2_0/replay_context_id_transition.py',
        'tests/parity/context_id_8_2_0_probe.cpp', 'tests/parity/context_id_8_2_0_original.rs',
        'tests/parity/context_id_corpus_8_2_0.json',
    ]
    names += [relative(B / name) for name in [
        'rollup_navigation_module_checkpoint.json', 'rollup_navigation_module_closing_seal.json',
        'rollup_navigation_module_artifact_lifecycle.json', 'context_id_native_initial_build.log',
        'context_id_creation_reference_contract.json', 'context_id_transition_controls.py',
        'context_id_close_checkpoint.py', 'm1_creation_native_build.log', 'm1_creation_native_results.xml',
        'm1_model_json_receipt_discovery.json', 'm1_current_native.json', 'm1_current_native_build.log',
        'm1_current_native_inventory.json.gz', 'm1_current_native_results.xml',
        'm1_current_native_tests.log', 'm1_current_native_LastTest.log',
    ]]
    names += [relative(path) for directory in ['context_id_original', 'context_id_original_initial_compile']
              for path in sorted((B / directory).rglob('*')) if path.is_file()]
    return sorted(set(names))


def main():
    c.require(not FREEZE.exists() and not RECEIPT.exists() and not PATCH.exists(),
              'Completed source transitions are immutable')
    parent = c.strict_json(PARENT.read_text())
    saved = c.strict_json(PREIMAGES.read_text())
    c.require(saved['parent_sha256'] == c.digest(PARENT), 'Parent freeze differs')
    old = parent['production_sha256'] | parent['acceptance_sha256']
    before = {}
    for name, sha in old.items():
        if name in saved['inputs']:
            entry = saved['inputs'][name]
            data = gzip.decompress(base64.b64decode(entry['gzip_base64'], validate=True))
            c.require(hashlib.sha256(data).hexdigest() == sha == entry['sha256'],
                      'Captured parent differs: ' + name)
        else:
            data = (c.ROOT / name).read_bytes()
            c.require(hashlib.sha256(data).hexdigest() == sha, 'Uncaptured source change: ' + name)
        before[name] = data
    validate_production({name: before[name] for name in parent['production_sha256']},
                        {name: (c.ROOT / name).read_bytes() for name in parent['production_sha256']})
    production = {name: c.digest(c.ROOT / name) for name in parent['production_sha256']}
    acceptance = {name: c.digest(c.ROOT / name) for name in parent['acceptance_sha256']}
    acceptance.update({name: c.digest(c.ROOT / name) for name in additions()})
    after = production | acceptance
    added = sorted(set(after) - set(old))
    changes = [{'path': name, 'before': old.get(name), 'after': sha}
               for name, sha in sorted(after.items()) if old.get(name) != sha]
    freeze = {'scope': 'Canonical creation identity, complete Context observations and current M1 native foundations; historical routing and complete M1/M0-M7 acceptance remain open',
              'production_file_count': len(production), 'acceptance_input_count': len(acceptance),
              'production_sha256': production, 'acceptance_sha256': acceptance}
    report = {'schema': 'teaql.cpp.context_id_source_transition.v1',
              'parent_freeze': relative(PARENT), 'parent_sha256': c.digest(PARENT),
              'preimages': relative(PREIMAGES), 'preimages_sha256': c.digest(PREIMAGES),
              'runner_sha256': c.digest(Path(__file__)), 'changes': changes,
              'only_production_change': CREATION}
    with tempfile.TemporaryDirectory(prefix='teaql_context_id_replay_') as temporary:
        owned = Path(temporary)
        tree = owned / 'tree'
        tree.mkdir()
        report['owned_replay_directory'] = str(owned)
        for name, data in before.items():
            path = tree / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        subprocess.run(['git', 'init', '--quiet'], cwd=tree, check=True)
        subprocess.run(['git', 'add', '--force', '--all'], cwd=tree, check=True)
        for name in after:
            path = tree / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes((c.ROOT / name).read_bytes())
        subprocess.run(['git', 'add', '--force', '--intent-to-add', '--', *added], cwd=tree, check=True)
        patch = subprocess.check_output(['git', 'diff', '--binary', '--no-ext-diff', '--no-renames'], cwd=tree)
        patch_file = owned / 'transition.patch'
        patch_file.write_bytes(patch)

        def verify(expected, absent):
            for name, sha in expected.items():
                c.require(c.digest(tree / name) == sha, 'Source replay differs: ' + name)
            c.require(all(not (tree / name).exists() for name in absent), 'Added input survives reverse replay')

        def apply(reverse=False):
            flags = ['--reverse'] if reverse else []
            subprocess.run(['git', 'apply', '--check', *flags, str(patch_file)], cwd=tree, check=True)
            subprocess.run(['git', 'apply', *flags, str(patch_file)], cwd=tree, check=True)

        verify(after, [])
        apply(reverse=True)
        verify(old, added)
        apply()
        verify(after, [])
        apply(reverse=True)
        verify(old, added)
        report['full_forward_reverse_replay_verified'] = True
        report['replay_file_bytes_removed'] = sum(path.stat().st_size for path in owned.rglob('*') if path.is_file())
        report['patch_sha256'] = hashlib.sha256(patch).hexdigest()
        PATCH.write_bytes(gzip.compress(patch, mtime=0))
        report['patch_gzip_sha256'] = c.digest(PATCH)
    report['owned_replay_removed'] = not owned.exists()
    c.require(report['owned_replay_removed'], 'Owned replay cleanup failed')
    FREEZE.write_text(json.dumps(freeze, indent=2) + '\n')
    report['source_freeze'] = relative(FREEZE)
    report['source_freeze_sha256'] = c.digest(FREEZE)
    RECEIPT.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({'production': len(production), 'acceptance': len(acceptance),
                      'changes': len(changes), 'removed_bytes': report['replay_file_bytes_removed']}))


if __name__ == '__main__':
    main()
