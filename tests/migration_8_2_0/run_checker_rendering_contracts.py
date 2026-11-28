"""Verify actual Context deletion, checked models and explicit destination copies."""
import argparse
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
    parser.add_argument('--profile', choices=['native', 'sanitize'], required=True)
    parser.add_argument('--case', choices=['lifetimes', 'graph'], required=True)
    args = parser.parse_args()
    receipt = args.receipt.resolve()
    require(not receipt.exists() and receipt.parent.is_dir(), 'Preserve previous lifetime evidence')
    job = load_worker()
    source = Path(__file__).with_name('checker_rendering_lifetimes.cpp' if args.case == 'lifetimes' else 'checker_graph_messages.cpp')
    build = ROOT / ('build_sanitize_current' if args.profile == 'sanitize' else 'build_native_current')
    entries = job.strict_json((build / 'compile_commands.json').read_bytes())
    entry = next(row for row in entries if row['file'].endswith('/teaql_runtime/src/checker_messages/catalog.cpp'))
    command = shlex.split(entry['command'])
    index = command.index('-o')
    del command[index:index + 2]
    command = [value for value in command if value not in ['-c', entry['file']]]
    packages = ['teaql_runtime', 'teaql_sql', 'teaql_data_service', 'teaql_core', 'teaql_memory']
    libraries = [build / package / ('lib' + package + '.a') for package in packages]
    require(all(path.is_file() for path in libraries), 'Build the selected current Runtime first')
    record = dict(schema='teaql.cpp.checker_rendering_contracts.v1', case=args.case, complete=False, profile=args.profile,
        production_sha256=current_sources(), source_sha256=digest(source.read_bytes()),
        driver_sha256=digest(Path(__file__).read_bytes()),
        libraries_sha256={str(path): digest(path.read_bytes()) for path in libraries},
        steps=[], whole_goal_complete=False)

    def save():
        receipt.write_text(json.dumps(record, indent=2) + '\n')

    owned = None
    save()
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_checker_message_lifetimes_') as directory:
            owned = Path(directory)
            executable = owned / 'lifetimes'
            environment = dict(os.environ, TEAQL_LOG_ENDPOINT='off')
            if args.profile == 'sanitize':
                environment.update(ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',
                                   UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1')
            for label, argv in [('compile', [*command, str(source), '-Wl,--start-group', *map(str, libraries),
                '-Wl,--end-group', '-lpthread', '-ldl', '-lm', '-o', str(executable)]), ('execute', [str(executable)])]:
                result = job.run_owned(argv, cwd=build, env=environment, timeout=600)
                record['steps'].append(dict(label=label, command=argv, exit_code=result.returncode,
                                            stdout=result.stdout, stderr=result.stderr))
                save()
                require(result.returncode == 0, 'Checker message lifetime failure: ' + label)
                if label == 'compile':
                    record['binary_bytes_removed'] = executable.stat().st_size
                else:
                    require(result.stdout == ('Context rendering lifetimes and destination copies verified\n' if args.case == 'lifetimes' else 'Selected graph message locations and origin scopes verified\n'),
                            'Require the complete actual-close and retention workflow')
            require(current_sources() == record['production_sha256']
                and digest(source.read_bytes()) == record['source_sha256'], 'Keep the observed sources exact')
            record['complete'] = True
    except BaseException as error:
        record['error'] = type(error).__name__ + ': ' + str(error)
        raise
    finally:
        record['owned_tree_removed'] = owned is None or not owned.exists()
        save()
    print(json.dumps({key: record[key] for key in ['complete', 'profile', 'binary_bytes_removed']}))


if __name__ == '__main__':
    main()
