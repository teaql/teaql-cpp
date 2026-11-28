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

import shared_descriptors_inputs as c

B = c.ROOT / 'measurements/migration/2026_11_23_rust_8_2_0'
PARENT = B / 'indexed_ledger_source_freeze.json'
PREIMAGES = B / 'shared_descriptors_parent_inputs.json'
FREEZE = B / 'shared_descriptors_source_freeze.json'
RECEIPT = B / 'shared_descriptors_transition.json'
PATCH = B / 'shared_descriptors.patch.gz'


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
    new_names = [
        'docs/parity/v8_2_0/shared_descriptors_plan.md',
        'docs/parity/v8_2_0/shared_descriptors_checkpoint.md',
        'teaql_core/tests/shared_descriptors_8_2_0_tests.cpp',
        'tests/migration_8_2_0/check_shared_descriptors_syntax.py',
        'tests/migration_8_2_0/shared_descriptors_inputs.py',
        'tests/migration_8_2_0/shared_descriptors_contract.py',
        'tests/migration_8_2_0/shared_descriptors_controls.py',
        'tests/migration_8_2_0/shared_descriptors_compiler.py',
        'tests/migration_8_2_0/run_shared_descriptors_original.py',
        'tests/migration_8_2_0/run_shared_descriptors_original_tests.py',
        'tests/migration_8_2_0/record_shared_descriptors_profiles.py',
        'tests/migration_8_2_0/replay_shared_descriptors_transition.py',
        'tests/migration_8_2_0/shared_descriptors_header_bridge.cpp',
        'tests/migration_8_2_0/shared_descriptors_mixed_consumer.cpp',
        'tests/parity/shared_descriptors_corpus_8_2_0.json',
        'tests/parity/shared_descriptors_8_2_0_original.rs',
        'tests/parity/shared_descriptors_8_2_0_probe.cpp',
        'tests/support/shared_descriptors_observer.hpp',
        'tests/support/shared_descriptors_mixed_fixture.hpp',
        'measurements/migration/2026_11_23_rust_8_2_0/shared_descriptors_transition_controls.py',
    ]
    new = [c.ROOT / name for name in new_names]
    for directory in ['shared_descriptors_original', 'shared_descriptors_original_tests']:
        new += sorted(path for path in (B / directory).rglob('*') if path.is_file())
    production = {name: c.digest(c.ROOT / name) for name in parent['production_sha256']}
    production.update({name: c.digest(c.ROOT / name) for name in [
        'teaql_core/include/teaql/core/detail/metadata_fields.hpp',
        'teaql_runtime/include/teaql/runtime/detail/model_descriptor_cache.hpp']})
    acceptance = {name: c.digest(c.ROOT / name) for name in parent['acceptance_sha256']}
    acceptance.update({relative(path): c.digest(path) for path in new})
    after = production | acceptance
    changes = [{'path': name, 'before': old.get(name), 'after': sha}
               for name, sha in sorted(after.items()) if old.get(name) != sha]
    freeze = {'scope': 'Shared Context-owned descriptor data, exact raw metadata observations and trusted cached factory delivery; finalized consumers, broader historical routing, generation and every unfinished M0-M7 exit remain open',
              'production_file_count': len(production), 'acceptance_input_count': len(acceptance),
              'production_sha256': production, 'acceptance_sha256': acceptance}
    report = {'schema': 'teaql.cpp.shared_descriptors_transition.v1',
              'parent_freeze': relative(PARENT), 'parent_sha256': c.digest(PARENT),
              'preimages': relative(PREIMAGES), 'preimages_sha256': c.digest(PREIMAGES),
              'runner_sha256': c.digest(Path(__file__)), 'changes': changes}
    owned = None
    with tempfile.TemporaryDirectory(prefix='teaql_shared_descriptors_replay_') as temporary:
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
