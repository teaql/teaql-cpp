"""Verify synchronous callback teardown rejects before releasing active payloads."""
import argparse
import json
import os
from pathlib import Path
import shlex
import tempfile

from run_generator_compiler import load_worker
from module_factory_sources import ROOT, current_sources, digest, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', choices=['native', 'sanitize'], required=True)
    parser.add_argument('--receipt', type=Path, required=True)
    args = parser.parse_args()
    receipt = args.receipt.resolve()
    require(not receipt.exists(), 'Preserve earlier callback evidence')
    job = load_worker()
    build = ROOT / ('build_native_current' if args.profile == 'native' else 'build_sanitize_current')
    source = Path(__file__).with_name('expression_callback_close_probe.cpp')
    entries = job.strict_json((build / 'compile_commands.json').read_bytes())
    entry = next(v for v in entries if v['file'].endswith('/teaql_runtime/tests/entity_expression_tests.cpp'))
    command = shlex.split(entry['command'])
    index = command.index('-o')
    del command[index:index + 2]
    command = [v for v in command if v not in ['-c', entry['file']]]
    libraries = [build / p / ('lib' + p + '.a') for p in [
        'teaql_provider_sqlite', 'teaql_runtime', 'teaql_sql', 'teaql_data_service', 'teaql_core', 'teaql_memory']]
    libraries.append(ROOT / '.tools/toolchains/sqlite-3.53.2/lib_native/libsqlite3.a')
    require(all(p.is_file() for p in libraries), 'Build this profile before consuming its output')
    record = dict(schema='teaql.cpp.m6_expression_callback_close.v1', complete=False, profile=args.profile,
        production_sha256=current_sources(), source_sha256=digest(source.read_bytes()),
        driver_sha256=digest(Path(__file__).read_bytes()),
        libraries_sha256={str(p): digest(p.read_bytes()) for p in libraries}, steps=[], whole_goal_complete=False)

    def save():
        receipt.write_text(json.dumps(record, indent=2) + '\n')

    save()
    environment = dict(os.environ, TEAQL_LOG_ENDPOINT='off')
    if args.profile == 'sanitize':
        environment.update(ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',
                           UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1')
    with tempfile.TemporaryDirectory(prefix='teaql_expression_callback_close_') as temporary:
        owned = Path(temporary)
        executable = owned / 'probe'
        argv = [*command, str(source), '-Wl,--start-group', *map(str, libraries),
                '-Wl,--end-group', '-pthread', '-ldl', '-lm', '-o', str(executable)]
        for label, argv, expected in [('compile', argv, 0),
            *[(mode, [str(executable), mode], 86) for mode in ['map', 'and_then', 'fallback']]]:
            result = job.run_owned(argv, cwd=ROOT, env=environment, timeout=600)
            record['steps'].append(dict(label=label, command=argv, exit_code=result.returncode,
                                        stdout=result.stdout, stderr=result.stderr))
            save()
            require(result.returncode == expected, 'Wrong synchronous teardown boundary: ' + label)
            if label != 'compile':
                require(not result.stdout and not result.stderr,
                        'Reentrant teardown must stop before sanitizer or runtime diagnostics')
        record['binary_bytes_removed'] = executable.stat().st_size
    require(not owned.exists() and current_sources() == record['production_sha256'],
            'Require disposal and unchanged runtime source')
    record.update(complete=True, owned_tree_removed=True)
    save()
    print(json.dumps(dict(complete=True, profile=args.profile, reentrant_close_cases=3,
                         binary_bytes_removed=record['binary_bytes_removed'])))


if __name__ == '__main__':
    main()
