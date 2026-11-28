"""Run complete Core E observations and explicit-domain lifetime checks."""
import argparse
import gzip
import json
import os
from pathlib import Path
import shlex
import tempfile

from run_generator_compiler import load_worker
from module_factory_sources import ROOT, current_sources, require, digest
import eval_location_oracle as oracle


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--receipt', type=Path, required=True)
    parser.add_argument('--profile', choices=['native', 'sanitize', 'modules_native'], required=True)
    args = parser.parse_args()
    job = load_worker()
    receipt = args.receipt.resolve()
    require(not receipt.exists(), 'Preserve previous evidence')
    source = ROOT / 'tests/parity/eval_location_8_2_0_probe.cpp'
    lifetime = ROOT / 'tests/migration_8_2_0/eval_location_lifetimes.cpp'
    build = ROOT / dict(native='build_native_current', sanitize='build_sanitize_current',
                        modules_native='build_modules_native')[args.profile]
    entries = job.strict_json((build / 'compile_commands.json').read_bytes())
    entry = next(row for row in entries if row['file'].endswith('/teaql_core/src/eval_location.cpp'))
    command = shlex.split(entry['command'])
    index = command.index('-o')
    del command[index:index + 2]
    command = [v for v in command if v not in ['-c', entry['file']]]
    require(not any('teaql_runtime' in v or 'teaql_sql' in v or 'teaql_data_service' in v for v in command),
            'Core-only consumers cannot see Runtime, SQL or DataService')
    libraries = [build / p / ('lib' + p + '.a') for p in ['teaql_core', 'teaql_memory']]
    module_flags = []
    modules = []
    if args.profile == 'modules_native':
        for p in ['teaql_core', 'teaql_memory', 'teaql_async']:
            pcm = build / 'modules/CMakeFiles' / (p + '_module.dir') / (p + '.pcm')
            modules.append(pcm)
            module_flags.append('-fmodule-file=' + p + '=' + str(pcm))
            libraries.append(build / 'modules' / ('lib' + p + '_module.a'))
        module_flags.append('-DTEAQL_EVAL_LOCATION_MODULE=1')
    require(all(p.is_file() for p in [*libraries, *modules]), 'Build the required profile first')
    expected = oracle.expected()
    record = dict(schema='teaql.cpp.m6_eval_location_current.v1', complete=False, profile=args.profile,
        production_sha256=current_sources(), source_sha256={str(p.relative_to(ROOT)): digest(p.read_bytes())
            for p in [source, lifetime]}, driver_sha256=digest(Path(__file__).read_bytes()),
        oracle_sha256=digest(Path(oracle.__file__).read_bytes()),
        libraries_sha256={str(p): digest(p.read_bytes()) for p in libraries},
        modules_sha256={str(p): digest(p.read_bytes()) for p in modules}, steps=[], whole_goal_complete=False)

    def save():
        receipt.write_text(json.dumps(record, indent=2) + '\n')

    save()
    with tempfile.TemporaryDirectory(prefix='teaql_eval_location_current_') as temporary:
        owned = Path(temporary)
        environment = dict(os.environ, TEAQL_LOG_ENDPOINT='off')
        if args.profile == 'sanitize':
            environment.update(ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',
                               UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1')
        removed = 0
        for label, fixture in [('observations', source), ('lifetimes', lifetime)]:
            executable = owned / label
            flags = module_flags if label == 'observations' else []
            for action, argv in [('compile', [*command, *flags, str(fixture), '-Wl,--start-group',
                *map(str, libraries), '-Wl,--end-group', '-lpthread', '-o', str(executable)]),
                ('execute', [str(executable)])]:
                result = job.run_owned(argv, cwd=build, env=environment, timeout=600)
                step = dict(label=label + '/' + action, command=argv, exit_code=result.returncode,
                            stderr=result.stderr)
                if action == 'execute' and label == 'observations':
                    step['stdout_sha256'] = digest(result.stdout.encode())
                else:
                    step['stdout'] = result.stdout
                record['steps'].append(step)
                save()
                require(result.returncode == 0, 'Core E workflow failed: ' + step['label'])
                if action == 'execute':
                    if label == 'observations':
                        actual = job.strict_json(result.stdout)
                        (receipt.with_suffix('.observations.json.gz')).write_bytes(
                            gzip.compress(result.stdout.encode(), mtime=0))
                        record['records_compared'] = oracle.compare(actual)
                    else:
                        require(result.stdout == 'Core E diagnostics retain explicit domains and survive allocation failure\n',
                                'Require the complete lifetime workflow')
            removed += executable.stat().st_size
    require(not owned.exists() and current_sources() == record['production_sha256'],
            'Require cleanup and unchanged current source')
    record.update(complete=True, observation_count=len(expected), owned_tree_removed=True,
                  binary_bytes_removed=removed)
    save()
    print(json.dumps({k: record[k] for k in ['complete', 'profile', 'records_compared', 'binary_bytes_removed']}))


if __name__ == '__main__':
    main()
