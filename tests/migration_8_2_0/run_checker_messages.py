"""Execute complete current Checker messages against the locked public original."""
import argparse
import gzip
import json
import os
from pathlib import Path
import shlex
import tempfile

from run_generator_compiler import load_worker
from module_factory_sources import ROOT, BASE, current_sources, require, digest
import checker_messages_oracle as oracle


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--receipt', type=Path, required=True)
    parser.add_argument('--profile', choices=['native', 'sanitize', 'modules_native'], required=True)
    args = parser.parse_args()
    job = load_worker()
    receipt = args.receipt.resolve()
    require(not receipt.exists() and receipt.parent.is_dir(), 'Preserve every previous Checker message run')
    source = ROOT / 'tests/parity/checker_messages_8_2_0_probe.cpp'
    original_source = ROOT / 'tests/parity/checker_messages_8_2_0_original.rs'
    original = job.strict_json(oracle.ORIGINAL.read_bytes())
    expected = oracle.observations(original, original, original_source.read_bytes())
    build = ROOT / dict(native='build_native_current', sanitize='build_sanitize_current',
                        modules_native='build_modules_native')[args.profile]
    entries = job.strict_json((build / 'compile_commands.json').read_bytes())
    file = '/teaql_runtime/src/lib.cppm' if args.profile == 'modules_native' else '/teaql_runtime/src/checker_messages/catalog.cpp'
    entry = next(row for row in entries if row['file'].endswith(file) and '-c ' in row['command'])
    command = shlex.split(entry['command'])
    index = command.index('-o')
    del command[index:index + 2]
    command = [value for value in command if value not in ['-c', entry['file']] and not value.startswith('@')]
    packages = ['teaql_runtime', 'teaql_sql', 'teaql_data_service', 'teaql_core', 'teaql_async', 'teaql_memory']
    libraries = [build / package / ('lib' + package + '.a') for package in packages if package != 'teaql_async']
    modules = []
    if args.profile == 'modules_native':
        for package in packages:
            path = build / 'modules/CMakeFiles' / (package + '_module.dir') / (package + '.pcm')
            modules.append(path)
            command.append('-fmodule-file=' + package + '=' + str(path))
            libraries.append(build / 'modules' / ('lib' + package + '_module.a'))
        command.append('-DTEAQL_CHECKER_MESSAGES_MODULE=1')
    require(all(path.is_file() for path in [*libraries, *modules]), 'Build the required current profile first')
    record = dict(schema='teaql.cpp.checker_messages_current.v1', complete=False, profile=args.profile,
        production_sha256=current_sources(), source_sha256=digest(source.read_bytes()),
        original_source_sha256=digest(original_source.read_bytes()), original_sha256=oracle.ORIGINAL_SHA256,
        oracle_sha256=digest(Path(oracle.__file__).read_bytes()), driver_sha256=digest(Path(__file__).read_bytes()),
        source_guard_sha256=digest(Path(__file__).with_name('module_factory_sources.py').read_bytes()),
        libraries_sha256={str(path): digest(path.read_bytes()) for path in libraries},
        modules_sha256={str(path): digest(path.read_bytes()) for path in modules},
        expected=expected, steps=[], whole_goal_complete=False)

    def save():
        receipt.write_text(json.dumps(record, indent=2, ensure_ascii=False) + '\n')

    owned = None
    save()
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_checker_messages_current_') as directory:
            owned = Path(directory)
            executable = owned / 'observer'
            environment = dict(os.environ, TEAQL_LOG_ENDPOINT='off', TEAQL_CHECKER_MESSAGE_CASES=str(oracle.CORPUS))
            if args.profile == 'sanitize':
                environment.update(ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',
                                   UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1')
            for label, argv in [('compile', [*command, str(source), '-Wl,--start-group', *map(str, libraries),
                '-Wl,--end-group', '-lpthread', '-ldl', '-lm', '-o', str(executable)]), ('execute', [str(executable)])]:
                result = job.run_owned(argv, cwd=build, env=environment, timeout=600)
                step = dict(label=label, command=argv, exit_code=result.returncode, stderr=result.stderr)
                if label == 'execute':
                    step['stdout_sha256'] = digest(result.stdout.encode())
                else:
                    step['stdout'] = result.stdout
                record['steps'].append(step)
                save()
                require(result.returncode == 0, 'Public Checker message workflow failed: ' + label)
                if label == 'compile':
                    record['binary_bytes_removed'] = executable.stat().st_size
                else:
                    actual = job.strict_json(result.stdout)
                    record['actual'] = actual
                    (receipt.with_suffix('.observations.json.gz')).write_bytes(gzip.compress(result.stdout.encode(), mtime=0))
                    save()
                    require(oracle.canonical(actual) == oracle.canonical(expected),
                            'Complete public Checker observations differ; no normalization is allowed')
            require(current_sources() == record['production_sha256']
                and digest(source.read_bytes()) == record['source_sha256'], 'Keep every measured source unchanged')
            record.update(complete=True, records_compared=len(expected['cases']))
    except BaseException as error:
        record['error'] = type(error).__name__ + ': ' + str(error)
        raise
    finally:
        record['owned_tree_removed'] = owned is None or not owned.exists()
        save()
    print(json.dumps({key: record[key] for key in ['complete', 'profile', 'records_compared', 'binary_bytes_removed']}))


if __name__ == '__main__':
    main()
