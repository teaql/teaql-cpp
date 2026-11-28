#!/usr/bin/env python3
"""Run the unchanged locked requested-list-count tests in an owned disposable tree."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tarfile
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
BASE = ROOT / 'measurements/migration/2026_11_23_rust_8_2_0/runtime_helper_original'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def validate_log(source, exit_code):
    counts = re.findall(r'test result: ok[.] (\d+) passed; (\d+) failed; (\d+) ignored;', source)
    names = re.findall(r'^test (requested_list_count_tests::[^ ]+) [.]\.\. ok$', source, re.M)
    if exit_code != 0 or counts != [('7', '0', '0')] or len(names) != 7 or len(set(names)) != 7:
        raise RuntimeError('All seven unchanged tests must execute once without failures or skips')
    return names


def main():
    target = json.loads((ROOT / 'migration_targets.lock.json').read_text())['runtime']
    reference = ROOT / target['reference']
    commit = subprocess.check_output(['git', '-C', str(reference), 'rev-parse', 'HEAD'], text=True).strip()
    dirty = subprocess.check_output(['git', '-C', str(reference), 'status', '--porcelain'], text=True).strip()
    if commit != target['commit'] or dirty:
        raise RuntimeError('A clean exact locked runtime reference is required')
    if not os.environ.get('CC'):
        raise RuntimeError('Activate the locked native toolchain first')
    BASE.mkdir(parents=True, exist_ok=True)
    report = {'scope': 'Unchanged source tests only; five count-derivation and two Rust telemetry ownership tests. This is not full C++ helper or telemetry parity.',
              'runtime_commit': commit, 'commands': [], 'tests_passed': 0,
              'reference_inputs': {path: digest(reference / path) for path in [
                  'teaql-runtime/src/generated_support.rs', 'teaql-runtime/src/requested_list_count_tests.rs',
                  'teaql-runtime/src/data_service/resolved.rs', 'teaql-runtime/src/data_service/relation.rs']}}
    started = time.monotonic()
    code = 1
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_runtime_helper_original_') as directory:
            owned = Path(directory)
            report['disposable_directory'] = directory
            try:
                archive = owned / 'source.tar'
                with archive.open('wb') as output:
                    subprocess.run(['git', '-C', str(reference), 'archive', commit], stdout=output, check=True)
                with tarfile.open(archive) as source:
                    source.extractall(owned, filter='data')
                archive.unlink()
                env = os.environ.copy()
                overrides = {'CARGO_TARGET_DIR': str(owned / 'target'), 'CARGO_INCREMENTAL': '0',
                             'CARGO_PROFILE_TEST_DEBUG': '0', 'CARGO_PROFILE_DEV_DEBUG': '0',
                             'CARGO_PROFILE_TEST_DEBUG_ASSERTIONS': 'true',
                             'CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER': env['CC']}
                env.update(overrides)
                report['environment_overrides'] = overrides
                argv = ['cargo', 'test', '-p', 'teaql-runtime', '--lib', 'requested_list_count_tests::', '--locked', '--offline', '-j', '4']
                with (BASE / 'original_tests.log').open('w') as output:
                    step = subprocess.run(argv, cwd=owned, env=env, stdout=output, stderr=subprocess.STDOUT)
                report['commands'].append({'argv': argv, 'exit_code': step.returncode})
                names = validate_log((BASE / 'original_tests.log').read_text(), step.returncode)
                report['tests_passed'] = len(names)
                report['test_names'] = names
                code = 0
            finally:
                report['disposed_allocated_bytes'] = int(subprocess.check_output(['du', '-s', '-B1', str(owned)], text=True).split()[0])
    finally:
        report.update(exit_code=code, seconds=round(time.monotonic() - started, 2),
                      disposable_removed=not Path(report.get('disposable_directory', '/nonexistent')).exists())
        (BASE / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps({key: report[key] for key in ['exit_code', 'tests_passed', 'disposable_removed', 'seconds']}))
    return code


if __name__ == '__main__':
    raise SystemExit(main())
