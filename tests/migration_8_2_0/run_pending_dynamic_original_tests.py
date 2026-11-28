"""Execute unchanged dynamic-field runtime/provider tests on the locked Rust crates."""
import argparse
import gzip
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile

import dynamic_checker_inputs as c

REFERENCE = c.ROOT / '.reference/teaql_rs_8_2_0'
COMMIT = 'ebbc6c3ef3f241e4f35f4db997944fe31853cc51'
TELEMETRY_NOTICE = ('TeaQL telemetry: supported, disabled. Enable full masked diagnostics with '
                    'TEAQL_TELEMETRY_ENABLED=true TEAQL_TELEMETRY_SERVICE_NAME=<application-name> '
                    'TEAQL_TELEMETRY_OTLP_ENDPOINT=<collector-url>\n')


def validate_test_log(log, expected_names):
    # The original process notice can interrupt a test harness status line.
    # Preserve raw output and admit only its complete, exact known bytes.
    names = re.findall(r'(?m)^test ([A-Za-z0-9_:]+) \.\.\. ok$',
                       log.replace(TELEMETRY_NOTICE, ''))
    counts = re.findall(r'test result: ok\. (\d+) passed; 0 failed; 0 ignored;', log)
    c.require(len(counts) == 2 and sorted(names) == sorted(expected_names) and
              sum(map(int, counts)) == len(expected_names),
              'Every unchanged original test must execute without a skip')
    return list(map(int, counts))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output-directory', type=Path, required=True)
    args = parser.parse_args()
    destination = args.output_directory.resolve()
    c.require(not destination.exists(), 'Completed original receipts are immutable')
    c.require(bool(os.environ.get('CC')), 'Activate the pinned toolchain first')

    def git(*arguments):
        return subprocess.check_output(['git', '-C', str(REFERENCE), *arguments],
                                       text=True).strip()

    c.require(git('rev-parse', 'HEAD') == COMMIT and not git('status', '--porcelain'),
              'The exact clean locked reference is required')
    names = git('ls-files', '*.rs', 'Cargo.toml', '**/Cargo.toml',
                'Cargo.lock', '**/Cargo.lock').splitlines()
    sources = {name: c.digest(REFERENCE / name) for name in names}
    destination.mkdir(parents=True)
    report = {'schema': 'teaql.cpp.pending_dynamic_original_tests.v1',
              'runtime_commit': COMMIT, 'source_sha256': sources,
              'runner_sha256': c.digest(Path(__file__)),
              'inputs_sha256': c.digest(Path(c.__file__)),
              'initial_free_bytes': shutil.disk_usage(c.ROOT).free, 'commands': []}
    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_pending_dynamic_original_') as temporary:
            owned = Path(temporary)
            report['owned_directory'] = str(owned)
            archive = owned / 'source.tar'
            with archive.open('wb') as output:
                subprocess.run(['git', '-C', str(REFERENCE), 'archive', COMMIT],
                               stdout=output, check=True)
            with tarfile.open(archive) as source:
                source.extractall(owned, filter='data')
            archive.unlink()
            try:
                probe = owned / 'probe'
                (probe / 'src').mkdir(parents=True)
                (probe / 'src/main.rs').write_text('fn main() {}\n')
                additions = ['teaql-core', 'teaql-macros', 'teaql-data-service',
                             'teaql-sql', 'teaql-provider-sqlite']
                manifest = (owned / 'examples/inheritance-save/Cargo.toml').read_text()
                manifest = manifest.replace('path = "lib"',
                                            'path = "../examples/inheritance-save/lib"')
                manifest = manifest.replace('path = "../../teaql-', 'path = "../teaql-')
                declaration = ''.join(name + ' = { path = "../' + name + '" }\n'
                                      for name in additions)
                manifest = manifest.replace('[dependencies]\n',
                                            '[dependencies]\n' + declaration +
                                            'futures-util = "0.3"\n' +
                                            'futures-executor = "=0.3.32"\nasync-trait = "0.1"\n')
                (probe / 'Cargo.toml').write_text(manifest)
                lock = (owned / 'examples/inheritance-save/Cargo.lock').read_text()
                roots = list(re.finditer(
                    r'(?ms)^\[\[package\]\]\nname = "inheritance-save-example"\n.*?(?=^\[\[package\]\]|\Z)',
                    lock))
                c.require(len(roots) == 1, 'The original root package must be unique')
                root = roots[0]
                match = re.search(r'dependencies = \[\n(.*?)\n\]', root.group(), re.S)
                c.require(match is not None, 'The root dependency list is required')
                dependencies = [json.loads(row.strip().rstrip(','))
                                for row in match[1].splitlines()]
                dependencies = sorted(set(dependencies + additions +
                                          ['futures-util', 'futures-executor', 'async-trait']))
                changed = root.group()[:match.start(1)] + ''.join(
                    ' ' + json.dumps(name) + ',\n' for name in dependencies).rstrip('\n') + \
                    root.group()[match.end(1):]
                lock = lock[:root.start()] + changed + lock[root.end():]
                workspace_lock = (owned / 'Cargo.lock').read_text()
                executor = list(re.finditer(
                    r'(?ms)^\[\[package\]\]\nname = "futures-executor"\nversion = "0.3.32"\n.*?(?=^\[\[package\]\]|\Z)',
                    workspace_lock))
                c.require(len(executor) == 1 and 'name = "futures-executor"' not in lock,
                          'Require the exact original workspace executor package')
                lock += executor[0].group()
                (probe / 'Cargo.lock').write_text(lock)
                report['probe_lock_derivation'] = (
                    'Expose already-locked core/macros/data-service/SQL/SQLite/futures dependencies '
                    'in the standalone root only; add futures-executor 0.3.32 with its exact '
                    'checksum/dependencies from the original workspace lock; every existing '
                    'standalone package resolution is preserved')
                report['probe_lock_sha256'] = c.digest(probe / 'Cargo.lock')
                copies = {
                    'teaql-runtime/tests/dynamic_field_query.rs':
                        'tests/runtime_dynamic_field_query.rs',
                    'teaql-runtime/tests/support/allocation_counter.rs':
                        'tests/support/allocation_counter.rs',
                    'teaql-provider-sqlite/tests/dynamic_field_storage.rs':
                        'tests/sqlite_dynamic_field_storage.rs',
                }
                for name, target in copies.items():
                    path = probe / target
                    path.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(owned / name, path)
                    c.require(c.digest(path) == sources[name], 'Copied original test changed')
                report['unchanged_tests'] = {name: sources[name] for name in copies}
                for name in ['Cargo.toml', 'Cargo.lock', 'src/main.rs']:
                    (destination / (name.replace('/', '_') + '.gz')).write_bytes(
                        gzip.compress((probe / name).read_bytes(), mtime=0))
                environment = dict(os.environ)
                overrides = {'CARGO_TARGET_DIR': str(owned / 'target'),
                             'CARGO_INCREMENTAL': '0', 'CARGO_PROFILE_DEV_DEBUG': '0',
                             'CARGO_PROFILE_DEV_DEBUG_ASSERTIONS': 'true',
                             'CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER': environment['CC'],
                             'TEAQL_LOG_ENDPOINT': 'off', 'TEAQL_TELEMETRY_ENABLED': 'false'}
                environment.update(overrides)
                report['environment_overrides'] = overrides
                rustc = Path(subprocess.check_output(['rustc', '--print', 'sysroot'],
                                                    text=True).strip()) / 'bin/rustc'
                report['rustc_sha256'] = c.digest(rustc)
                report['rustc_version'] = subprocess.check_output([str(rustc), '-Vv'], text=True)
                command = ['cargo', 'test', '--manifest-path', str(probe / 'Cargo.toml'),
                           '--test', 'runtime_dynamic_field_query', '--test',
                           'sqlite_dynamic_field_storage', '--locked', '--offline', '-j', '4',
                           '--', '--test-threads=1']
                log = destination / 'unchanged_tests.log'
                with log.open('w') as output:
                    result = subprocess.run(command, cwd=owned, env=environment,
                                            stdout=output, stderr=subprocess.STDOUT)
                report['commands'].append({'command': command, 'exit_code': result.returncode})
                c.require(result.returncode == 0, 'Unchanged original test execution failed')
                expected_names = []
                for name in copies:
                    if name.endswith('allocation_counter.rs'):
                        continue
                    expected_names += re.findall(
                        r'#\[(?:tokio::)?test\]\s*(?:async\s+)?fn\s+(\w+)\s*\(',
                        (owned / name).read_text())
                counts = validate_test_log(log.read_text(), expected_names)
                report['expected_test_names'] = expected_names
                c.require(c.digest(probe / 'Cargo.lock') == report['probe_lock_sha256'],
                          'The standalone lock changed')
                c.require(all(c.digest(owned / name) == digest == c.digest(REFERENCE / name)
                              for name, digest in sources.items()), 'Original sources changed')
                report.update(status='passed', exit_code=0, suites_passed=counts,
                              tests_passed=sum(counts), sources_unchanged=True,
                              probe_lock_unchanged=True)
            finally:
                report['owned_bytes_removed'] = sum(path.stat().st_size
                    for path in owned.rglob('*') if path.is_file())
    except Exception as error:
        report.update(status='failed', exit_code=1, error=str(error))
        raise
    finally:
        report['owned_directory_removed'] = owned is not None and not owned.exists()
        report['whole_stage_complete'] = False
        report['artifacts'] = {path.name: c.digest(path) for path in destination.iterdir()
                               if path.is_file()}
        (destination / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({'passed': report['tests_passed'],
                      'removed_bytes': report['owned_bytes_removed']}))


if __name__ == '__main__':
    main()
