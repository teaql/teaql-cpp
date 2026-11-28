"""Run the complete locked Rust crate in an owned, disposable workspace."""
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
import finalized_consumers_corpus as c


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--output-directory', type=Path, required=True)
    args = parser.parse_args()
    destination = args.output_directory.resolve()
    c.require(not destination.exists(), 'Original receipts are immutable')
    c.require(bool(os.environ.get('CC')), 'Activate the pinned toolchain first')
    def git(*arguments):
        return subprocess.check_output(['git', '-C', str(c.REFERENCE), *arguments], text=True).strip()
    c.require(git('rev-parse', 'HEAD') == c.COMMIT and not git('status', '--porcelain'), 'Exact clean original required')
    source_names = git('ls-files', '*.rs', 'Cargo.toml', '**/Cargo.toml', 'Cargo.lock', '**/Cargo.lock').splitlines()
    source_hashes = {name: c.digest(c.REFERENCE / name) for name in source_names}
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    fixture = c.ROOT / 'tests/parity/finalized_consumers_8_2_0_original.rs'
    destination.mkdir(parents=True)
    report = {'schema': 'teaql.cpp.finalized_consumers_original.v1', 'runtime_commit': c.COMMIT,
        'corpus_sha256': c.digest(c.CORPUS), 'fixture_sha256': c.digest(fixture),
        'inputs_sha256': c.digest(Path(c.__file__)), 'ownership_inputs_sha256': c.digest(c.ROOT / 'tests/migration_8_2_0/finalized_consumers_inputs.py'), 'runner_sha256': c.digest(Path(__file__)),
        'source_sha256': source_hashes, 'initial_free_bytes': shutil.disk_usage(c.ROOT).free, 'commands': []}
    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_finalized_consumers_original_') as temporary:
            owned = Path(temporary)
            report['owned_directory'] = str(owned)
            archive = owned / 'source.tar'
            with archive.open('wb') as output:
                subprocess.run(['git', '-C', str(c.REFERENCE), 'archive', c.COMMIT], stdout=output, check=True)
            with tarfile.open(archive) as source:
                source.extractall(owned, filter='data')
            archive.unlink()
            try:
                probe = owned / 'probe'
                (probe / 'src').mkdir(parents=True)
                manifest = (owned / 'examples/inheritance-save/Cargo.toml').read_text()
                manifest = manifest.replace('path = "lib"', 'path = "../examples/inheritance-save/lib"')
                manifest = manifest.replace('path = "../../teaql-', 'path = "../teaql-')
                manifest = manifest.replace('[dependencies]\n', '[dependencies]\nteaql-core = { path = "../teaql-core" }\nteaql-macros = { path = "../teaql-macros" }\n')
                (probe / 'Cargo.toml').write_text(manifest)
                original_lock = (owned / 'examples/inheritance-save/Cargo.lock').read_text()
                matches = list(re.finditer(r'(?ms)^\[\[package\]\]\nname = "inheritance-save-example"\n.*?(?=^\[\[package\]\]|\Z)', original_lock))
                c.require(len(matches) == 1, 'Original root lock package differs')
                package = matches[0].group()
                if ' "teaql-core",' not in package:
                    c.require(package.count('dependencies = [\n') == 1, 'Original root dependency shape differs')
                    changed = package.replace('dependencies = [\n', 'dependencies = [\n "teaql-core",\n "teaql-macros",\n')
                    original_lock = original_lock[:matches[0].start()] + changed + original_lock[matches[0].end():]
                (probe / 'Cargo.lock').write_text(original_lock)
                report['probe_lock_derivation'] = 'Add already-locked core/macros direct dependencies to the standalone root; preserve every original resolution and source'
                report['probe_lock_sha256'] = c.digest(probe / 'Cargo.lock')
                shutil.copyfile(fixture, probe / 'src/main.rs')
                (probe / 'tests').mkdir(parents=True)
                names = ['checker_fixed_values.rs', 'checker_privacy.rs']
                for source_name in names:
                    shutil.copyfile(owned / 'teaql-runtime/tests' / source_name, probe / 'tests' / source_name)
                report['unchanged_test_sha256'] = {name: c.digest(probe / 'tests' / name) for name in names}
                for name in ['Cargo.toml', 'Cargo.lock', 'src/main.rs']:
                    (destination / (name.replace('/', '_') + '.gz')).write_bytes(gzip.compress((probe / name).read_bytes(), mtime=0))
                environment = dict(os.environ)
                overrides = {'CARGO_TARGET_DIR': str(owned / 'target'), 'CARGO_INCREMENTAL': '0',
                    'CARGO_PROFILE_DEV_DEBUG': '0', 'CARGO_PROFILE_DEV_DEBUG_ASSERTIONS': 'true',
                    'CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER': environment['CC'],
                    'TEAQL_LOG_ENDPOINT': 'off', 'TEAQL_TELEMETRY_ENABLED': 'false'}
                environment.update(overrides)
                report['environment_overrides'] = overrides
                actual_rustc = Path(subprocess.check_output(['rustc', '--print', 'sysroot'], text=True).strip()) / 'bin/rustc'
                report['rustc'] = str(actual_rustc)
                report['rustc_sha256'] = c.digest(actual_rustc)
                report['rustc_version'] = subprocess.check_output([str(actual_rustc), '-Vv'], text=True)
                command = ['cargo', 'build', '--manifest-path', str(probe / 'Cargo.toml'), '--locked', '--offline', '-j', '4']
                with (destination / 'build.log').open('w') as output:
                    result = subprocess.run(command, cwd=owned, env=environment, stdout=output, stderr=subprocess.STDOUT)
                report['commands'].append({'command': command, 'exit_code': result.returncode})
                c.require(result.returncode == 0, 'Original compilation failed')
                binary = owned / 'target/debug/inheritance-save-example'
                report['binary_sha256'] = c.digest(binary)
                command = ['cargo', 'test', '--manifest-path', str(probe / 'Cargo.toml'),
                    '--test', 'checker_fixed_values', '--test', 'checker_privacy', '--locked', '--offline', '-j', '4']
                with (destination / 'unchanged_tests.log').open('w') as output:
                    tests = subprocess.run(command, cwd=owned, env=environment, stdout=output, stderr=subprocess.STDOUT)
                report['commands'].append({'command': command, 'exit_code': tests.returncode})
                c.require(tests.returncode == 0, 'Unchanged Checker/privacy tests failed')
                command = [str(binary)]
                result = subprocess.run(command, cwd=owned, env=environment, text=True, capture_output=True,
                    input=''.join(json.dumps(case) + '\n' for case in cases), timeout=180)
                (destination / 'stdout.ndjson.gz').write_bytes(gzip.compress(result.stdout.encode(), mtime=0))
                (destination / 'stderr.log').write_text(result.stderr)
                report['commands'].append({'command': command, 'exit_code': result.returncode})
                startup = ('TeaQL telemetry: supported, disabled. Enable full masked diagnostics with '
                           'TEAQL_TELEMETRY_ENABLED=true TEAQL_TELEMETRY_SERVICE_NAME=<application-name> '
                           'TEAQL_TELEMETRY_OTLP_ENDPOINT=<collector-url>\n')
                report['expected_process_stderr'] = startup
                c.require(result.returncode == 0 and result.stderr == startup,
                          'Original execution/startup report differs')
                observations = [c.strict_json(line) for line in result.stdout.splitlines()]
                c.require(len(observations) == len(cases), 'Original observation count differs')
                for case, row in zip(cases, observations, strict=True):
                    c.require(type(row['id']) is int and row['id'] == case['id'], 'Original operation identity differs')
                (destination / 'observations.json.gz').write_bytes(gzip.compress((json.dumps(observations, indent=2, ensure_ascii=False) + '\n').encode(), mtime=0))
                report.update(status='passed', exit_code=0, case_count=len(cases), observation_count=len(observations))
                c.require(c.digest(probe / 'Cargo.lock') == report['probe_lock_sha256'], 'The probe lock changed')
                c.require(all(c.digest(owned / name) == sha == c.digest(c.REFERENCE / name) for name, sha in source_hashes.items()), 'Original source changed')
                report['sources_unchanged'] = True
                report['probe_lock_unchanged'] = True
            finally:
                report['owned_bytes_removed'] = sum(path.stat().st_size for path in owned.rglob('*') if path.is_file())
    except Exception as error:
        report.update(status='failed', exit_code=1, error=str(error))
        raise
    finally:
        report['owned_directory_removed'] = owned is not None and not owned.exists()
        report['whole_stage_complete'] = False
        report['artifacts'] = {path.name: c.digest(path) for path in sorted(destination.iterdir()) if path.is_file()}
        (destination / 'report.json').write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
