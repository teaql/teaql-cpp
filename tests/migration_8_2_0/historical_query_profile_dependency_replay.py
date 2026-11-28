"""Complete the original profile CLI's implicit native binary dependencies."""
import gzip
import json
import os
import signal
from pathlib import Path
import shutil
import subprocess
import tempfile
import time

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
import historical_logging as original
import historical_query_replay as query_replay

MISSING = ['teaql_audit_event_probe', 'teaql_log_formatter_probe',
           'teaql_runtime_id_model_probe', 'teaql_sqlite_decoding_checked_probe']


def main():
    evidence = BASE / 'historical_query_original_profile_dependencies'
    require(not evidence.exists(), 'Preserve the original profile dependency run')
    original_inventory = strict_json(gzip.decompress(
        (BASE / 'historical_query_original_native/native/complete_inventory.json.gz').read_bytes()).decode())
    owner = next(row for row in original_inventory['tests'] if row['name'] == 'profile_public_cli_source_rust_parity')
    old_checkout = Path(owner['command'][1]).parents[1]
    old_build = old_checkout / 'build_native_current'
    registry_path = ROOT / 'tests/parity/profile_public_cli_source_contracts_5_0_6.json'
    registry = strict_json(registry_path.read_text())
    targets = sorted(set(registry['native_roles'].values()))
    require(sorted(name for name in targets if not (old_build / name).is_file()) == MISSING,
            'The complete implicit profile dependency gap differs')
    require(original.git(old_checkout, 'rev-parse', 'HEAD') == original.CPP,
            'The cached profile observers must be original')
    evidence.mkdir()
    (evidence / 'collector.py').write_bytes(Path(__file__).read_bytes())
    record = {'schema': 'teaql.cpp.historical_query_profile_dependencies.v1', 'complete': False,
        'cpp_commit': original.CPP, 'runtime_commit': original.RUST, 'generator_commit': original.GENERATOR,
        'collector_sha256': digest(Path(__file__)), 'registry_sha256': digest(registry_path),
        'native_roles': registry['native_roles'], 'built_targets': MISSING, 'reused_binaries': {},
        'commands': [], 'whole_stage_complete': False, 'whole_goal_complete': False,
        'scope': 'Original complete 7308-outcome debug profile CLI; four fresh original targets plus three byte-identical already-linked original observers'}
    owned = Path(tempfile.mkdtemp(prefix='teaql_historical_query_profile_'))
    checkout = owned / 'checkpoint'
    try:
        record['owned_directory'] = str(owned)
        checkout = owned / 'checkpoint'
        links, adapters = {}, {}
        attached = False
        try:
            cache = owned / 'cached_observers'
            cache.mkdir()
            for name in targets:
                if name in MISSING:
                    continue
                path, destination = old_build / name, cache / name
                before = digest(path)
                shutil.copyfile(path, destination)
                destination.chmod(path.stat().st_mode)
                require(digest(destination) == before == digest(path), 'Original cached observer bytes differ')
                record['reused_binaries'][name] = {'sha256': before, 'bytes': path.stat().st_size}
            record['original_runner_pid'] = 508815
            while Path('/proc/508815').exists():
                time.sleep(0.5)
            require(shutil.disk_usage(ROOT).free > 10 * 1024**3, 'The missing original targets need owned build space')

            def run(argv, label):
                with (evidence / (label + '.log')).open('w') as output:
                    process = subprocess.Popen(argv, cwd=checkout if attached else ROOT,
                        stdout=output, stderr=subprocess.STDOUT, start_new_session=True)
                    try:
                        code = process.wait()
                    except BaseException:
                        os.killpg(process.pid, signal.SIGTERM)
                        try:
                            process.wait(timeout=15)
                        except subprocess.TimeoutExpired:
                            os.killpg(process.pid, signal.SIGKILL)
                            process.wait()
                        raise
                record['commands'].append({'argv': argv, 'exit_code': code,
                    'log': label + '.log', 'log_sha256': digest(evidence / (label + '.log'))})
                require(code == 0, 'Original profile dependency command failed: ' + label)

            run(['git', 'worktree', 'add', '--detach', str(checkout), original.CPP], 'checkout')
            attached = True
            require(not original.git(checkout, 'status', '--porcelain'), 'Start from the clean exact original source')
            links[checkout / '.tools'] = ROOT / '.tools'
            (checkout / '.reference').mkdir()
            for name in ['teaql-rs', 'teaql_code_gen']:
                links[checkout / '.reference' / name] = ROOT / '.reference' / name
            for path, source in links.items():
                path.symlink_to(source, target_is_directory=True)
            for name in query_replay.LOCATION_SCRIPTS:
                path = checkout / name
                require(digest(path) == digest(ROOT / name), 'An original source-location adapter changed bytes')
                adapters[name] = (path.read_bytes(), path.stat().st_mode)
                path.unlink()
                path.symlink_to(ROOT / name)
            run(['cmake', '--preset', 'native'], 'configure')
            build = checkout / 'build_native_current'
            for name in record['reused_binaries']:
                shutil.copyfile(cache / name, build / name)
                (build / name).chmod((cache / name).stat().st_mode)
            run(['cmake', '--build', '--preset', 'native', '--target', *MISSING, '-j', '4'], 'build')
            record['binaries'] = {name: {'sha256': digest(build / name), 'bytes': (build / name).stat().st_size}
                                  for name in targets}
            require(all(record['binaries'][name] == item for name, item in record['reused_binaries'].items()),
                    'The reused original observers changed')
            inventory = subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'])
            path = evidence / 'complete_inventory.json.gz'
            path.write_bytes(gzip.compress(inventory, mtime=0))
            record['inventory_sha256'] = digest(path)
            run(['ctest', '--test-dir', str(build), '-R', '^profile_public_cli_source_rust_parity$',
                 '--output-on-failure', '--output-junit', str(evidence / 'results.xml')], 'tests')
            source = build / 'Testing/Temporary/LastTest.log'
            shutil.copyfile(source, evidence / 'original_LastTest.log')
            record['executed_command_log_sha256'] = digest(evidence / 'original_LastTest.log')
            record['junit_sha256'] = digest(evidence / 'results.xml')
            record['production_sources_unchanged'] = all(digest(checkout / name) == checksum
                for name, checksum in original.expected_sources().items())
            require(record['production_sources_unchanged'], 'Original production changed during the profile replay')
            record['complete'] = True
        finally:
            for name, (data, mode) in adapters.items():
                path = checkout / name
                require(path.is_symlink(), 'An original adapter changed')
                path.unlink()
                path.write_bytes(data)
                path.chmod(mode)
            for path in links:
                if path.is_symlink():
                    path.unlink()
            references = checkout / '.reference'
            if references.is_dir() and not any(references.iterdir()):
                references.rmdir()
            build = checkout / 'build_native_current'
            record['owned_build_bytes_removed'] = sum(path.stat().st_size for path in build.rglob('*')
                if path.is_file() and not path.is_symlink()) if build.is_dir() else 0
            if build.is_dir():
                shutil.rmtree(build)
            if attached:
                record['checkpoint_clean'] = not original.git(checkout, 'status', '--porcelain', '--untracked-files=all')
                record['nested_repositories_absent'] = not any(path != checkout / '.git' for path in checkout.rglob('.git'))
                require(record['checkpoint_clean'] and record['nested_repositories_absent'],
                        'Inspect changed source before removing the original profile worktree')
                subprocess.run(['git', 'worktree', 'remove', str(checkout)], cwd=ROOT, check=True)
            record['worktree_removed'] = not checkout.exists()
            record['owned_nonbuild_bytes_removed'] = sum(path.stat().st_size for path in owned.rglob('*')
                if path.is_file() and not path.is_symlink())
            (evidence / 'report.json').write_text(json.dumps(record, indent=2) + '\n')
    finally:
        if not checkout.exists():
            shutil.rmtree(owned)
        else:
            record['retained_reason'] = 'Preserve unexpected original source changes or nested repositories for inspection'
        record['owned_directory_removed'] = not owned.exists()
        (evidence / 'report.json').write_text(json.dumps(record, indent=2) + '\n')
    require(record['complete'] and record['owned_directory_removed'], 'The original profile dependency replay is incomplete')
    (evidence / 'report.json').write_text(json.dumps(record, indent=2) + '\n')
    print(json.dumps({'complete_profile_native_observations': 7308, 'original_targets_built': len(MISSING),
                      'original_observers_reused': len(record['reused_binaries'])}))


if __name__ == '__main__':
    main()
