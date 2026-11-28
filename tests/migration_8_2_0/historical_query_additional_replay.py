"""Execute complete original query-input adapter consumers omitted from the first inventory."""
import argparse
import gzip
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
import historical_logging as helper
import historical_entity_runtime as audit
import historical_query_module_replay as module_runner
import historical_query_read_view as read_view
from historical_inmemory import fixture_closure
from historical_query_source_objects import hashes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', choices=['native', 'modules_native'], required=True)
    parser.add_argument('--record-directory', type=Path, required=True)
    args = parser.parse_args()
    evidence = args.record_directory.resolve()
    require(not evidence.exists(), 'Preserve the original additional-consumer execution')
    primary_pid = 552366 if args.profile == 'native' else 554419
    while Path('/proc', str(primary_pid)).exists():
        time.sleep(0.5)
    require(shutil.disk_usage(ROOT).free > 20 * 1024**3, 'Original consumer execution needs owned build space')
    registry_name = 'tests/parity/query_input_cli_source_contracts_5_0_6.json'
    registry = strict_json((ROOT / registry_name).read_text())
    require(digest(ROOT / registry_name) == hashes([registry_name])[registry_name],
            'Use the unchanged complete original query-input registry')
    additional = registry['additional_consumers']
    require(len(additional) == 2, 'Preserve both original generated adapter consumers')
    if args.profile == 'native':
        inventory_path = BASE / 'historical_query_original_native/native/complete_inventory.json.gz'
        targets = sorted({row['binary'] for row in registry['contracts'] + additional})
        tests = sorted([row['test'] for row in additional] + ['query_input_cli_source_rust_parity'])
    else:
        inventory_path = BASE / 'historical_entity_runtime_original/modules_native/complete_inventory.json.gz'
        targets = sorted(row['binary'].replace('teaql_', 'teaql_module_', 1) for row in additional)
        tests = sorted('module_' + row['test'] for row in additional)
    original_inventory = strict_json(gzip.decompress(inventory_path.read_bytes()).decode())
    specification = {'preset': args.profile, 'targets': targets, 'tests': tests,
                     'fixture_closure': fixture_closure(original_inventory, tests)}
    evidence.mkdir(parents=True)
    shutil.copyfile(Path(__file__), evidence / 'collector.py')
    record = {'schema': 'teaql.cpp.historical_query_additional_original.v1', 'complete': False,
        'cpp_commit': helper.CPP, 'runtime_commit': helper.RUST, 'generator_commit': helper.GENERATOR,
        'collector_sha256': digest(Path(__file__)), 'registry_sha256': digest(ROOT / registry_name),
        'specification': specification, 'commands_waited_for_primary_pid': primary_pid,
        'whole_stage_complete': False, 'whole_goal_complete': False}
    owned = Path(tempfile.mkdtemp(prefix='teaql_historical_query_additional_original_'))
    checkout = owned / 'checkpoint'
    links, adapters, saved_environment = {}, {}, {}
    attached = False
    try:
        record['owned_directory'] = str(owned)
        with (evidence / 'checkout.log').open('w') as output:
            subprocess.run(['git', 'worktree', 'add', '--detach', str(checkout), helper.CPP], cwd=ROOT,
                           stdout=output, stderr=subprocess.STDOUT, check=True)
        attached = True
        require(not helper.git(checkout, 'status', '--porcelain'), 'Start from the exact clean original source')
        links[checkout / '.tools'] = ROOT / '.tools'
        (checkout / '.reference').mkdir()
        for name in ['teaql-rs', 'teaql_code_gen']:
            links[checkout / '.reference' / name] = ROOT / '.reference' / name
        for path, target in links.items():
            path.symlink_to(target, target_is_directory=True)
        for name in module_runner.LOCATION_SCRIPTS:
            path = checkout / name
            require(digest(path) == digest(ROOT / name), 'An original location adapter changed source bytes')
            adapters[name] = (path.read_bytes(), path.stat().st_mode)
            path.unlink()
            path.symlink_to(ROOT / name)
        directory, overrides = audit.install_auditor(owned, checkout)
        changed = {}
        for name in helper.git(checkout, 'ls-files').splitlines():
            source, current = checkout / name, ROOT / name
            if source.is_file() and (not current.is_file() or digest(source) != digest(current)):
                changed[name] = {'path': str(source), 'sha256': digest(source)}
        record['original_read_view'] = read_view.install(directory, ROOT, changed)
        saved_environment = {key: os.environ.get(key) for key in overrides}
        os.environ.update(overrides)
        record['profile'] = helper.execute_frontend(checkout, evidence / args.profile, specification)
        observed = {}
        for path in sorted(directory.glob('reads_*.json')):
            for name, checksum in strict_json(path.read_text()).items():
                require(digest(Path(name)) == checksum, 'An actual original input changed during execution')
                observed[name] = checksum
        require(observed, 'The original source/input readers must actually execute')
        record['actual_input_sha256'] = observed
        record['production_sources_unchanged'] = all(digest(checkout / name) == checksum
            for name, checksum in helper.expected_sources().items())
        require(record['production_sources_unchanged'], 'Original production changed during the additional execution')
        record['complete'] = True
    finally:
        for key, value in saved_environment.items():
            if value is None:
                os.environ.pop(key, None)
            else:
                os.environ[key] = value
        for name, (data, mode) in adapters.items():
            path = checkout / name
            require(path.is_symlink(), 'The owned original location adapter changed')
            path.unlink()
            path.write_bytes(data)
            path.chmod(mode)
        for path in links:
            if path.is_symlink():
                path.unlink()
        references = checkout / '.reference'
        if references.is_dir() and not any(references.iterdir()):
            references.rmdir()
        for name in ['build_native_current', 'build_modules_native']:
            build = checkout / name
            if build.is_dir():
                record.setdefault('remaining_owned_build_bytes_removed', {})[name] = sum(
                    path.stat().st_size for path in build.rglob('*') if path.is_file() and not path.is_symlink())
                shutil.rmtree(build)
        if attached:
            record['checkpoint_clean'] = not helper.git(checkout, 'status', '--porcelain', '--untracked-files=all')
            record['nested_repositories_absent'] = not any(path != checkout / '.git' for path in checkout.rglob('.git'))
            require(record['checkpoint_clean'] and record['nested_repositories_absent'],
                    'Preserve unexpected original source before cleanup')
            record['owned_source_bytes_removed'] = sum(path.stat().st_size for path in checkout.rglob('*')
                if path.is_file() and not path.is_symlink())
            subprocess.run(['git', 'worktree', 'remove', str(checkout)], cwd=ROOT, check=True)
        record['worktree_removed'] = not checkout.exists()
        if record['worktree_removed']:
            shutil.rmtree(owned)
        record['owned_directory_removed'] = not owned.exists()
        (evidence / 'report.json').write_text(json.dumps(record, indent=2) + '\n')
    require(record['complete'] and record['owned_directory_removed'], 'The complete original adapter consumers have not passed')
    print(json.dumps({'profile': args.profile, 'passed': len(specification['fixture_closure']),
        'built_original_targets': len(targets), 'whole_stage_complete': False}))


if __name__ == '__main__':
    main()
