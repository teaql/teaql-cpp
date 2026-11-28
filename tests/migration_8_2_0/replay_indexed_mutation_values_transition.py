#!/usr/bin/env python3
"""Reconstruct the sparse mutation values and historical route source transition."""
import base64
import gzip
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

import runtime_subtype_contract as c

B = c.ROOT / 'measurements/migration/2026_11_23_rust_8_2_0'
PARENT = B / 'indexed_symbols_source_freeze.json'
PREIMAGES = B / 'indexed_mutation_values_parent_inputs.json'
FREEZE = B / 'indexed_mutation_values_source_freeze.json'
RECEIPT = B / 'indexed_mutation_values_transition.json'
PATCH = B / 'indexed_mutation_values.patch.gz'


def relative(path):
    return str(path.relative_to(c.ROOT))


def main():
    c.require(not FREEZE.exists() and not RECEIPT.exists() and not PATCH.exists(),
              'Completed source transitions are immutable')
    parent = c.strict_json(PARENT.read_text())
    preimages = c.strict_json(PREIMAGES.read_text())
    c.require(preimages['parent_sha256'] == c.digest(PARENT), 'Parent freeze differs')
    old = parent['production_sha256'] | parent['acceptance_sha256']
    before = {}
    for name, sha in old.items():
        if name in preimages['inputs']:
            entry = preimages['inputs'][name]
            data = gzip.decompress(base64.b64decode(entry['gzip_base64'], validate=True))
            c.require(hashlib.sha256(data).hexdigest() == sha == entry['sha256'],
                      'Captured parent differs: ' + name)
        else:
            data = (c.ROOT / name).read_bytes()
            c.require(hashlib.sha256(data).hexdigest() == sha, 'Uncaptured source change: ' + name)
        before[name] = data
    new = [c.ROOT / name for name in [
        'docs/parity/v8_2_0/indexed_mutation_values_plan.md',
        'docs/parity/v8_2_0/indexed_mutation_values_checkpoint.md',
        'docs/parity/v8_2_0/historical_mutation_values_routing_contracts.json',
        'docs/parity/baselines/mutation_values_v5_0_6_checkpoint.lock.json',
        'cmake/historical_mutation_values.cmake',
        'teaql_provider_sqlite/tests/provider_sqlite_tests.cpp',
        'measurements/migration/2026_11_23_rust_8_2_0/indexed_mutation_values_legacy_sqlite_selection.json',
        'tests/migration_8_2_0/indexed_mutation_values_inputs.py',
        'tests/migration_8_2_0/indexed_mutation_values_contract.py',
        'tests/migration_8_2_0/indexed_mutation_values_controls.py',
        'tests/migration_8_2_0/indexed_mutation_values_compiler.py',
        'tests/migration_8_2_0/run_indexed_mutation_values_original.py',
        'tests/migration_8_2_0/historical_mutation_values.py',
        'tests/migration_8_2_0/historical_mutation_values_contract.py',
        'tests/migration_8_2_0/historical_mutation_values_registration.py',
        'tests/migration_8_2_0/preflight_historical_mutation_values.py',
        'tests/migration_8_2_0/record_indexed_mutation_values_profiles.py',
        'tests/migration_8_2_0/replay_indexed_mutation_values_transition.py',
        'tests/migration_8_2_0/indexed_mutation_values_header_bridge.cpp',
        'tests/migration_8_2_0/indexed_mutation_values_mixed_consumer.cpp',
        'tests/parity/indexed_mutation_values_corpus_8_2_0.json',
        'tests/parity/indexed_mutation_values_8_2_0_original.rs',
        'tests/parity/indexed_mutation_values_8_2_0_probe.cpp',
        'tests/support/indexed_mutation_values_mixed_fixture.hpp',
        'tests/support/indexed_mutation_values_observer.hpp',
        'tests/support/indexed_mutation_values_observer_std.hpp',
        'teaql_core/tests/indexed_mutation_values_8_2_0_tests.cpp',
        'measurements/migration/2026_11_23_rust_8_2_0/indexed_mutation_values_transition_controls.py',
        'measurements/migration/2026_11_23_rust_8_2_0/historical_mutation_values_initial_runner.py.gz',
        'measurements/migration/2026_11_23_rust_8_2_0/historical_mutation_values_runner_transition.json',
        'measurements/migration/2026_11_23_rust_8_2_0/indexed_mutation_values_before_native.json.gz',
        'measurements/migration/2026_11_23_rust_8_2_0/indexed_mutation_values_before_modules_native.json.gz',
    ]]
    for directory in ['indexed_mutation_values_original', 'indexed_mutation_values_historical', 'indexed_mutation_values_historical_preflight']:
        new += sorted(path for path in (B / directory).rglob('*') if path.is_file())
    production = {name: c.digest(c.ROOT / name) for name in parent['production_sha256']}
    production.update({name: c.digest(c.ROOT / name) for name in [
        'teaql_core/include/teaql/core/mutation_values.hpp',
        'teaql_core/src/mutation_values.cpp']})
    acceptance = {name: c.digest(c.ROOT / name) for name in parent['acceptance_sha256']}
    acceptance.update({relative(path): c.digest(path) for path in new})
    after = production | acceptance
    changes = [{'path': name, 'before': old.get(name), 'after': sha}
               for name, sha in sorted(after.items()) if old.get(name) != sha]
    freeze = {'scope': 'Sparse context-owned mutation values, exact locked-crate state observations and complete historical mutation routes; ledger/descriptor binding, generated delivery and M0-M7 remain open',
              'production_file_count': len(production), 'acceptance_input_count': len(acceptance),
              'production_sha256': production, 'acceptance_sha256': acceptance}
    report = {'schema': 'teaql.cpp.indexed_mutation_values_transition.v1',
              'parent_freeze': relative(PARENT), 'parent_sha256': c.digest(PARENT),
              'preimages': relative(PREIMAGES), 'preimages_sha256': c.digest(PREIMAGES),
              'runner_sha256': c.digest(Path(__file__)), 'changes': changes}
    owned = None
    with tempfile.TemporaryDirectory(prefix='teaql_indexed_mutation_values_replay_') as temporary:
        owned = Path(temporary)
        tree = owned / 'tree'
        tree.mkdir()
        report['owned_replay_directory'] = str(owned)
        for name, data in before.items():
            target = tree / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
        subprocess.run(['git', 'init', '--quiet'], cwd=tree, check=True)
        subprocess.run(['git', 'add', '--force', '--all'], cwd=tree, check=True)
        for name in after:
            target = tree / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes((c.ROOT / name).read_bytes())
        added = sorted(set(after) - set(old))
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
