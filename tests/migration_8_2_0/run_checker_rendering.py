"""Compare isolated Context rendering scenes with the unchanged locked original."""
import argparse
import gzip
import json
import os
from pathlib import Path
import shlex
import tempfile

from run_generator_compiler import load_worker
from module_factory_sources import ROOT, current_sources, require, digest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--receipt', type=Path, required=True)
    parser.add_argument('--profile', choices=['native', 'sanitize', 'modules_native'], required=True)
    parser.add_argument('--family', choices=['rendering', 'projection'], default='rendering')
    args = parser.parse_args()
    if args.family == 'projection':
        import checker_projection_oracle as oracle
    else:
        import checker_rendering_oracle as oracle
    job = load_worker()
    receipt = args.receipt.resolve()
    require(not receipt.exists() and receipt.parent.is_dir(), 'Preserve every rendering attempt')
    source = ROOT / 'tests/parity/checker_rendering_8_2_0_probe.cpp'
    original_source = ROOT / ('tests/parity/checker_' + args.family + '_8_2_0_original.rs')
    original = job.strict_json(oracle.ORIGINAL.read_bytes())
    expected = oracle.observations(original, original, original_source.read_bytes())
    corpus = job.strict_json(oracle.CORPUS.read_bytes())
    build = ROOT / dict(native='build_native_current', sanitize='build_sanitize_current',
                        modules_native='build_modules_native')[args.profile]
    entries = job.strict_json((build / 'compile_commands.json').read_bytes())
    file = '/teaql_runtime/src/lib.cppm' if args.profile == 'modules_native' else '/teaql_runtime/src/checker_messages/rendering.cpp'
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
        command.append('-DTEAQL_CHECKER_RENDERING_MODULE=1')
    require(all(path.is_file() for path in [*libraries, *modules]), 'Build the current required profile first')
    record = dict(schema='teaql.cpp.checker_rendering_current.v1', complete=False,
        profile=args.profile, family=args.family, production_sha256=current_sources(), source_sha256=digest(source.read_bytes()),
        original_source_sha256=digest(original_source.read_bytes()), original_sha256=oracle.ORIGINAL_SHA256,
        oracle_sha256=digest(Path(oracle.__file__).read_bytes()), driver_sha256=digest(Path(__file__).read_bytes()),
        source_guard_sha256=digest(Path(__file__).with_name('module_factory_sources.py').read_bytes()),
        libraries_sha256={str(path): digest(path.read_bytes()) for path in libraries},
        modules_sha256={str(path): digest(path.read_bytes()) for path in modules},
        expected=expected, actual=dict(input=expected['input'], profiles=[]), steps=[], whole_goal_complete=False)

    def save():
        receipt.write_text(json.dumps(record, indent=2, ensure_ascii=False) + '\n')

    owned = None
    save()
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_checker_rendering_') as directory:
            owned = Path(directory)
            executable = owned / 'observer'
            environment = dict(os.environ, TEAQL_LOG_ENDPOINT='off', TEAQL_CHECKER_RENDERING_CASES=str(oracle.CORPUS))
            environment.pop('TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS', None)
            environment.pop('TEAQL_CHECKER_RENDERING_SCENE', None)
            if args.profile == 'sanitize':
                environment.update(ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',
                                   UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1')
            argv = [*command, str(source), '-Wl,--start-group', *map(str, libraries),
                    '-Wl,--end-group', '-lpthread', '-ldl', '-lm', '-o', str(executable)]
            compiled = job.run_owned(argv, cwd=build, env=environment, timeout=600)
            record['steps'].append(dict(label='compile', command=argv, exit_code=compiled.returncode,
                                        stdout=compiled.stdout, stderr=compiled.stderr))
            save()
            require(compiled.returncode == 0, 'Context rendering observer compilation failed')
            record['binary_bytes_removed'] = executable.stat().st_size
            failed = []
            for profile, expected_profile in zip(corpus['profiles'], expected['profiles']):
                cases = []
                record['actual']['profiles'].append(dict(id=profile['name'], cases=cases))
                for index, scene in enumerate(corpus['cases']):
                    if profile['name'] not in scene['profiles']:
                        continue
                    child_environment = dict(environment, TEAQL_CHECKER_RENDERING_SCENE=str(index))
                    if profile['ack'] is not None:
                        child_environment['TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS'] = profile['ack']
                    result = job.run_owned([str(executable)], cwd=build, env=child_environment, timeout=120)
                    require(result.returncode == 0, 'Context rendering scene failed: ' + scene['id']
                            + '\n' + result.stderr)
                    row = dict(observation=job.strict_json(result.stdout),
                               warnings=[line for line in result.stderr.splitlines()
                                         if line.startswith('CHECKER_MESSAGE_')])
                    cases.append(row)
                    if oracle.canonical(row) != oracle.canonical(expected_profile['cases'][len(cases) - 1]):
                        failed.append(dict(profile=profile['name'], id=scene['id']))
                save()
            record['differences'] = failed
            record['records_compared'] = sum(len(profile['cases']) for profile in record['actual']['profiles'])
            raw = json.dumps(record['actual'], ensure_ascii=False).encode()
            receipt.with_suffix('.observations.json.gz').write_bytes(gzip.compress(raw, mtime=0))
            save()
            require(not failed and oracle.canonical(record['actual']) == oracle.canonical(expected),
                    'Complete Context rendering observations differ: ' + str(len(failed)))
            require(current_sources() == record['production_sha256']
                and digest(source.read_bytes()) == record['source_sha256'], 'Keep every measured source unchanged')
            record['complete'] = True
    except BaseException as error:
        record['error'] = type(error).__name__ + ': ' + str(error)
        raise
    finally:
        record['owned_tree_removed'] = owned is None or not owned.exists()
        save()
    print(json.dumps({key: record[key] for key in
        ['complete', 'profile', 'records_compared', 'binary_bytes_removed']}))


if __name__ == '__main__':
    main()
