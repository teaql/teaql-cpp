#!/usr/bin/env python3
"""Run original inherited-view tests and observations in a disposable locked tree."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile

import runtime_subtype_contract as c


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report-directory', type=Path, required=True)
    args = parser.parse_args()
    destination = args.report_directory.resolve()
    c.require(not destination.exists(), 'Original receipts are immutable')
    c.require(bool(os.environ.get('CC')), 'Activate the pinned toolchain first')
    reference = c.ROOT / '.reference/teaql_rs_8_2_0'

    def git(*args):
        return subprocess.check_output(['git', '-C', str(reference), *args], text=True).strip()

    c.require(git('rev-parse', 'HEAD') == c.COMMIT and not git('status', '--porcelain'),
              'The exact clean reference is required')
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    original_sources = {name: c.digest(reference / name) for name in git('ls-files', '*.rs').splitlines()}
    destination.mkdir(parents=True)
    for source in [Path(__file__), Path(c.__file__), c.CORPUS, c.FIXTURE]:
        shutil.copyfile(source, destination / source.name)
    report = {'schema': 'teaql.cpp.runtime_subtype_original_run.v1', 'runtime_commit': c.COMMIT,
              'original_source_count': len(original_sources), 'original_source_sha256': original_sources,
              'source_sha256': c.reference_hashes(), 'commands': [], 'initial_free_bytes': shutil.disk_usage(c.ROOT).free}
    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_runtime_subtype_original_') as temporary:
            owned = Path(temporary)
            report['owned_directory'] = str(owned)
            archive = owned / 'source.tar'
            with archive.open('wb') as output:
                subprocess.run(['git', '-C', str(reference), 'archive', c.COMMIT], stdout=output, check=True)
            with tarfile.open(archive) as source:
                source.extractall(owned, filter='data')
            archive.unlink()
            try:
                observer = owned / 'teaql-runtime/examples/cpp_runtime_subtype.rs'
                observer.parent.mkdir(exist_ok=True)
                observer.write_bytes(c.FIXTURE.read_bytes())
                with (owned / 'teaql-runtime/Cargo.toml').open('a') as output:
                    output.write('\n[[example]]\nname="cpp_runtime_subtype"\npath="examples/cpp_runtime_subtype.rs"\n')
                environment = dict(os.environ)
                environment.update({'CARGO_TARGET_DIR': str(owned / 'target'), 'CARGO_INCREMENTAL': '0',
                    'CARGO_PROFILE_DEV_DEBUG': '0', 'CARGO_PROFILE_TEST_DEBUG': '0',
                    'CARGO_PROFILE_DEV_DEBUG_ASSERTIONS': 'true', 'CARGO_PROFILE_TEST_DEBUG_ASSERTIONS': 'true',
                    'TEAQL_TELEMETRY_ENABLED': 'false', 'TEAQL_LOG_ENDPOINT': 'off'})
                report['cargo_environment'] = {k: v for k, v in environment.items() if k.startswith('CARGO_')}
                commands = [(['cargo', 'build', '-p', 'teaql-runtime', '--example', 'cpp_runtime_subtype'], None),
                    (['cargo', 'test', '-p', 'teaql-core', '--test', 'inherited_runtime_type'], 3),
                    (['cargo', 'test', '-p', 'teaql-runtime', '--test', 'inherited_type_identity'], 3)]
                for index, (command, count) in enumerate(commands):
                    command += ['--locked', '--offline', '-j', '4']
                    log = destination / f'original_{index}.log'
                    with log.open('w') as output:
                        completed = subprocess.run(command, cwd=owned, env=environment, stdout=output, stderr=subprocess.STDOUT)
                    report['commands'].append({'command': command, 'exit_code': completed.returncode,
                                              'log': log.name, 'log_sha256': c.digest(log)})
                    c.require(completed.returncode == 0, 'Original command failed: ' + str(log))
                    if count is not None:
                        match = re.search(r'test result: ok\. (\d+) passed; 0 failed; 0 ignored', log.read_text())
                        c.require(match is not None and int(match.group(1)) == count, 'Original test selection changed')
                executable = owned / 'target/debug/examples/cpp_runtime_subtype'
                values = c.observe(executable, cases, environment)
                record = {'schema': 'teaql.cpp.runtime_subtype_observations.v1', 'runtime_commit': c.COMMIT,
                          'corpus_sha256': c.digest(c.CORPUS), 'fixture_sha256': c.digest(c.FIXTURE),
                          'source_sha256': c.reference_hashes(), 'observations': values}
                c.validate_expected(record, cases)
                receipt = destination / 'observations.json'
                receipt.write_text(json.dumps(record, indent=2) + '\n')
                report.update({'exit_code': 0, 'original_tests_passed': 6, 'observation_count': len(values),
                               'observations_sha256': c.digest(receipt), 'binary_sha256': c.digest(executable)})
            finally:
                report['original_sources_unchanged'] = all(c.digest(owned / name) == value
                    for name, value in original_sources.items())
                report['lock_unchanged'] = c.digest(owned / 'Cargo.lock') == c.digest(reference / 'Cargo.lock')
                report['disposable_file_bytes'] = sum(path.stat().st_size for path in owned.rglob('*') if path.is_file())
    finally:
        report['disposable_outputs_removed'] = owned is None or not owned.exists()
        report['reference_still_clean'] = not git('status', '--porcelain')
        report['exit_code'] = report.get('exit_code', 1)
        report['final_free_bytes'] = shutil.disk_usage(c.ROOT).free
        (destination / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    c.require(all(report.get(k) is True for k in ['original_sources_unchanged', 'lock_unchanged',
              'disposable_outputs_removed', 'reference_still_clean']), 'Source integrity or cleanup failed')
    print(json.dumps({k: report[k] for k in ['original_tests_passed', 'observation_count', 'disposable_file_bytes']}))


if __name__ == '__main__':
    try:
        main()
    except (c.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit('Original typed-view run rejected: ' + str(error)) from error
