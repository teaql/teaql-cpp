"""Replay the original bare SQL query observer, units and complete fixtures."""
import argparse
import gzip
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

import historical_logging as original
from historical_inmemory import fixture_closure
from historical_query_inputs import ROOT, BASE, require, strict_json, digest

LOCATION_GATE = 'scripts/verify_sql_executor_driver_contracts_5_0_6.py'
CORPUS = 'tests/parity/sql_query_protocol_5_0_6_cases.json.gz'
SUPPORT = ['historical_logging.py', 'historical_inmemory.py', 'historical_query_inputs.py']


def specification(profile):
    require(profile in ['native', 'modules_native'], 'An explicit original frontend is required')
    prefix = 'module_' if profile == 'modules_native' else ''
    target_prefix = 'teaql_module_' if prefix else 'teaql_'
    inventory = BASE / ('historical_query_complete_original_modules_native/modules_native/'
        'complete_inventory.json.gz' if prefix else
        'historical_query_original_native/native/complete_inventory.json.gz')
    tests = [prefix + 'sql_query_executor_contracts', prefix + 'sql_query_rust_parity']
    document = strict_json(gzip.decompress(inventory.read_bytes()).decode())
    return {'preset': profile, 'tests': tests,
        'targets': [target_prefix + 'sql_query_tests', target_prefix + 'sql_query_probe'],
        'fixture_closure': fixture_closure(document, tests)}


def replay(profile, evidence):
    require(not evidence.exists(), 'Preserve every preceding original execution')
    require(shutil.disk_usage(ROOT).free > 10 * 1024**3, 'The owned build needs free disk space')
    for key, commit in [('teaql-rs', original.RUST), ('teaql_code_gen', original.GENERATOR)]:
        reference = ROOT / '.reference' / key
        require(original.git(reference, 'rev-parse', 'HEAD') == commit
            and not original.git(reference, 'status', '--porcelain'), 'Use the exact clean original references')
    for key in ['CC', 'CXX']:
        compiler = Path(os.environ.get(key, ''))
        require(compiler.is_file() and compiler.resolve().is_relative_to((ROOT / '.tools/toolchains').resolve()),
                'Activate the locked local tools before replay')
    expected = specification(profile)
    evidence.mkdir(parents=True)
    shutil.copyfile(Path(__file__), evidence / 'collector.py')
    record = {'schema': 'teaql.cpp.historical_sql_query_original.v1', 'complete': False,
        'cpp_commit': original.CPP, 'runtime_commit': original.RUST, 'generator_commit': original.GENERATOR,
        'collector_sha256': digest(Path(__file__)), 'specification': expected,
        'support_sha256': {name: digest(ROOT / 'tests/migration_8_2_0' / name) for name in SUPPORT},
        'corpus': CORPUS, 'corpus_sha256': digest(ROOT / CORPUS), 'observations': 767,
        'production_source_sha256': original.expected_sources(),
        'current_runtime_acceptance': False, 'whole_stage_complete': False, 'whole_goal_complete': False}
    owned = Path(tempfile.mkdtemp(prefix='teaql_historical_sql_query_'))
    checkout = owned / 'checkpoint'
    links, adapter = {}, None
    attached = False
    try:
        record['owned_directory'] = str(owned)
        with (evidence / 'checkout.log').open('w') as output:
            subprocess.run(['git', 'worktree', 'add', '--detach', str(checkout), original.CPP],
                           cwd=ROOT, stdout=output, stderr=subprocess.STDOUT, check=True)
        attached = True
        require(not original.git(checkout, 'status', '--porcelain'), 'The original checkout must start clean')
        require(all(digest(checkout / name) == checksum for name, checksum in original.expected_sources().items()),
                'Every original package source and test must be exact before compilation')
        links[checkout / '.tools'] = ROOT / '.tools'
        (checkout / '.reference').mkdir()
        for name in ['teaql-rs', 'teaql_code_gen']:
            links[checkout / '.reference' / name] = ROOT / '.reference' / name
        for path, target in links.items():
            path.symlink_to(target, target_is_directory=True)
        gate = checkout / LOCATION_GATE
        require(gate.read_bytes() == (ROOT / LOCATION_GATE).read_bytes(),
                'The original location-sensitive validator bytes must remain unchanged')
        adapter = (gate.read_bytes(), gate.stat().st_mode)
        record['location_adapter'] = {'path': LOCATION_GATE, 'sha256': digest(gate),
            'original_location': str(gate), 'execution_location': str(ROOT / LOCATION_GATE),
            'source_changed': False}
        gate.unlink()
        gate.symlink_to(ROOT / LOCATION_GATE)
        record['profile'] = original.execute_frontend(checkout, evidence / profile, expected)
        record['production_sources_unchanged'] = all(digest(checkout / name) == checksum
            for name, checksum in original.expected_sources().items())
        require(record['production_sources_unchanged'], 'Original package source changed during replay')
        record['complete'] = True
    except BaseException as error:
        record['error'] = str(error)
        raise
    finally:
        if adapter is not None:
            gate = checkout / LOCATION_GATE
            require(gate.is_symlink() and gate.resolve() == (ROOT / LOCATION_GATE).resolve(),
                    'Preserve an unexpectedly changed location adapter for inspection')
            gate.unlink()
            gate.write_bytes(adapter[0])
            gate.chmod(adapter[1])
        for path, target in links.items():
            if path.is_symlink() and path.resolve() == target.resolve():
                path.unlink()
        references = checkout / '.reference'
        if references.is_dir() and not any(references.iterdir()):
            references.rmdir()
        if attached:
            record['checkpoint_clean'] = not original.git(checkout, 'status', '--porcelain', '--untracked-files=all')
            record['nested_repositories_absent'] = not any(path != checkout / '.git' for path in checkout.rglob('.git'))
            if record['checkpoint_clean'] and record['nested_repositories_absent']:
                record['owned_source_bytes_removed'] = sum(path.stat().st_size for path in checkout.rglob('*')
                    if path.is_file() and not path.is_symlink())
                subprocess.run(['git', 'worktree', 'remove', str(checkout)], cwd=ROOT, check=True)
        record['worktree_removed'] = not checkout.exists()
        if record['worktree_removed'] and owned.is_dir():
            record['owned_support_bytes_removed'] = sum(path.stat().st_size for path in owned.rglob('*')
                if path.is_file() and not path.is_symlink())
            shutil.rmtree(owned)
        record['owned_directory_removed'] = not owned.exists()
        (evidence / 'report.json').write_text(json.dumps(record, indent=2) + '\n')
    require(record['complete'] and record['owned_directory_removed'], 'Original execution or cleanup is incomplete')
    print(json.dumps({'profile': profile, 'passed': len(expected['fixture_closure']),
        'historical_observations': 767, 'current_runtime_acceptance': False}))


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--profile', choices=['native', 'modules_native'], required=True)
    parser.add_argument('--record-directory', type=Path, required=True)
    args = parser.parse_args()
    replay(args.profile, args.record_directory.resolve())


if __name__ == '__main__':
    main()
