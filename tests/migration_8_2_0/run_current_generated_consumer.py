"""Execute a formal generated workflow through modules or an installed runtime."""
import argparse
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import tempfile

from run_generator_compiler import ROOT, load_worker
from query_metadata_observer_sources import current_sources
from service_source_package_binding import formal_inputs, require

PACKAGES = ['teaql_provider_sqlite', 'teaql_runtime', 'teaql_sql', 'teaql_data_service',
            'teaql_core', 'teaql_async', 'teaql_memory']
INPUT_NAMES = {'TEAQL_GENERATED_JSON_CASES', 'TEAQL_GENERATED_GRAPH_SAVE_CASES',
               'TEAQL_REQUEST_SCHEMA', 'TEAQL_REQUEST_ROWS', 'TEAQL_GENERATED_BUSINESS_ID_CASES',
               'TEAQL_GENERATED_INHERITED_GRAPH_CASES', 'TEAQL_GENERATED_INHERITED_CHECKER_CASES',
               'TEAQL_GENERATED_INHERITED_PROJECTION_CASES', 'TEAQL_GENERATED_INHERITED_SCOPED_PROJECTION_CASES',
               'TEAQL_GENERATED_JSON_BATCH_CASES'}


def canonical(value):
    return json.dumps(value, sort_keys=True, ensure_ascii=False, allow_nan=False)


def validate_baseline(baseline, generation_sha, production, source_sha):
    require(type(baseline) is dict and baseline.get('schema') == 'teaql.cpp.m6_generated_workflow.v1'
        and baseline.get('complete') is True and baseline.get('owned_directory_removed') is True
        and baseline.get('profile') == 'native'
        and baseline.get('generation_sha256') == generation_sha
        and baseline.get('production_sha256') == production
        and baseline.get('source_sha256') == source_sha,
        'Require the exact current native workflow for this formal generation')
    steps = baseline.get('steps')
    require(type(steps) is list and len(steps) == 2
        and [step['label'] for step in steps] == ['current_cpp_compile', 'current_cpp_execute']
        and all(type(step['exit_code']) is int and step['exit_code'] == 0 for step in steps)
        and type(steps[-1]['stdout']) is str and bool(steps[-1]['stdout']),
        'Native compilation and complete execution must have succeeded')


def quoted(path):
    value = str(path)
    require(not any(char in value for char in '\\";$\n\r'), 'Use a literal CMake path')
    return '"' + value + '"'


def inputs(args):
    job = load_worker()
    parent, _, _ = formal_inputs(args.generation, args.generated)
    baseline = job.strict_json(args.baseline.read_bytes())
    source = Path(baseline['source']).resolve()
    require(source.is_file() and source.is_relative_to(ROOT) and not source.is_symlink(),
            'Use the maintained workflow source, not an external replacement')
    production = current_sources()
    validate_baseline(baseline, job.sha(args.generation.read_bytes()), production,
                      job.sha(source.read_bytes()))
    require(args.namespace.isascii() and re.fullmatch('[a-z][a-z0-9_]*', args.namespace)
        and ('project(' + args.namespace + ' LANGUAGES CXX)') in
            (args.generated / 'lib/CMakeLists.txt').read_text(),
        'The consumer target must match the actual generated project')
    support = baseline['support_sources_sha256']
    require(type(support) is dict and all((ROOT / path).is_file()
        and (ROOT / path).resolve().is_relative_to(ROOT)
        and job.sha((ROOT / path).read_bytes()) == checksum for path, checksum in support.items()),
        'Preserve every native observer/input support source')
    fixture_environment = {}
    for value in args.input:
        name, separator, filename = value.partition('=')
        require(separator and name in INPUT_NAMES and name not in fixture_environment,
                'Use one explicit supported fixture binding per input name')
        path = Path(filename).resolve()
        require(path.is_file() and str(path.relative_to(ROOT)) in support,
                'A runtime fixture must be bound by the native workflow receipt')
        fixture_environment[name] = str(path)
    require(not args.receipt.exists() and args.receipt.parent.is_dir(), 'Preserve preceding consumer evidence')
    return parent, baseline, source, production, fixture_environment


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for name in ['generation', 'generated', 'baseline', 'receipt']:
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--namespace', required=True)
    parser.add_argument('--mode', choices=['modules', 'installed', 'installed_modules'], required=True)
    parser.add_argument('--input', action='append', default=[])
    parser.add_argument('--validate-only', action='store_true')
    args = parser.parse_args()
    args.generation, args.generated, args.baseline, args.receipt = [path.resolve() for path in
        [args.generation, args.generated, args.baseline, args.receipt]]
    parent, baseline, source, production, fixture_environment = inputs(args)
    if args.validate_only:
        print('Current consumer inputs verified; no compilation or execution claimed')
        return
    require(shutil.disk_usage(tempfile.gettempdir()).free >= 5 * 1024**3,
            'Current installed/module consumers require five GiB of free temporary space')
    job = load_worker()
    record = dict(schema='teaql.cpp.current_generated_delivery_consumer.v1', complete=False,
        mode=args.mode, production_sha256=production, source=str(source),
        source_sha256=job.sha(source.read_bytes()), generation_sha256=job.sha(args.generation.read_bytes()),
        baseline_sha256=job.sha(args.baseline.read_bytes()), generated_sources=parent['generated_sources'],
        support_sources_sha256=baseline['support_sources_sha256'], fixture_environment=fixture_environment,
        driver_source=Path(__file__).read_text(), steps=[], whole_stage_complete=False, whole_goal_complete=False)

    def save():
        args.receipt.write_text(json.dumps(record, indent=2) + '\n')

    def run(label, command, *, cwd=ROOT, failure=None):
        result = job.run_owned(command, cwd=cwd, env=environment, timeout=1200)
        record['steps'].append(dict(label=label, command=list(map(str, command)),
            exit_code=result.returncode, stdout=result.stdout, stderr=result.stderr,
            expected_failure=failure))
        save()
        if failure is None:
            require(result.returncode == 0, 'Current delivery consumer failed: ' + label)
        else:
            require(result.returncode != 0 and failure in result.stdout + result.stderr,
                    'Required delivery refusal is absent: ' + label)
        return result

    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_current_generated_consumer_') as temporary:
            owned = Path(temporary)
            environment = {key: value for key, value in os.environ.items() if key not in INPUT_NAMES}
            environment.update(fixture_environment)
            environment['TEAQL_LOG_ENDPOINT'] = str(owned / 'runtime.log')
            if args.mode == 'modules':
                build = ROOT / 'build_modules_native'
                entries = job.strict_json((build / 'compile_commands.json').read_bytes())
                entry = next(row for row in entries if row['file'].endswith(
                    '/modules/tests/teaql_provider_sqlite_lookup.cpp'))
                command = shlex.split(entry['command'])
                for flag in ['-o', '-MF', '-MT']:
                    while flag in command:
                        index = command.index(flag)
                        del command[index:index + 2]
                command = [part for part in command if part not in ['-c', '-MD', entry['file']]
                           and not part.startswith('@')]
                libraries, modules = [], []
                for package in PACKAGES:
                    if package != 'teaql_async':
                        libraries.append(build / package / ('lib' + package + '.a'))
                    pcm = build / 'modules/CMakeFiles' / (package + '_module.dir') / (package + '.pcm')
                    modules.append(pcm)
                    command.append('-fmodule-file=' + package + '=' + str(pcm))
                    libraries.append(build / 'modules' / ('lib' + package + '_module.a'))
                libraries.append(ROOT / '.tools/toolchains/sqlite-3.53.2/lib_native/libsqlite3.a')
                require(all(path.is_file() for path in [*libraries, *modules]), 'Complete the production module build first')
                record['module_sha256'] = {str(path): job.sha(path.read_bytes()) for path in modules}
                record['libraries_sha256'] = {str(path): job.sha(path.read_bytes()) for path in libraries}
                executable = owned / 'consumer'
                run('compile_module_consumer', [*command, '-DTEAQL_USE_MODULES=1',
                    '-I' + str(args.generated / 'lib/include'), str(source), '-Wl,--start-group',
                    *map(str, libraries), '-Wl,--end-group', '-lpthread', '-ldl', '-lm', '-o', str(executable)], cwd=build)
            else:
                module_mode = args.mode == 'installed_modules'
                prefix, consumer, build = owned / 'install', owned / 'application', owned / 'build'
                run('install_selected_runtime', ['cmake', '--install',
                    ROOT / ('build_modules_native' if module_mode else 'build_native_current'), '--prefix', prefix])
                record['installed_sha256'] = job.file_manifest(prefix)
                consumer.mkdir()
                (consumer / 'CMakeLists.txt').write_text(
                    'cmake_minimum_required(VERSION 4.4)\nproject(current_delivery LANGUAGES CXX)\n'
                    'find_package(teaql_cpp 0.2.0 EXACT CONFIG REQUIRED' + (' COMPONENTS modules' if module_mode else '') + ')\n'
                    'add_subdirectory(' + quoted(args.generated) + ' generated)\n'
                    'add_executable(consumer ' + quoted(source) + ')\n'
                    'target_link_libraries(consumer PRIVATE ' + args.namespace
                    + (' teaql::provider_sqlite_module' if module_mode else '') + ')\n'
                    + ('target_compile_definitions(consumer PRIVATE TEAQL_USE_MODULES=1)\n'
                       'set_target_properties(consumer PROPERTIES CXX_SCAN_FOR_MODULES ON)\n' if module_mode else ''))
                config = prefix / 'lib/cmake/teaql_cpp'
                run('configure_installed_consumer', ['cmake', '-S', consumer, '-B', build,
                    '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Debug', '-DCMAKE_CXX_FLAGS_DEBUG=-g1',
                    '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON', '-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF',
                    '-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF',
                    '-DCMAKE_TOOLCHAIN_FILE=' + str(ROOT / 'scripts/toolchains/clang_native.cmake'),
                    '-DCMAKE_MAKE_PROGRAM=' + str(ROOT / '.tools/toolchains/ninja-1.13.2/ninja'),
                    '-Dteaql_cpp_DIR=' + str(config),
                    '-DSQLite3_INCLUDE_DIR=' + str(ROOT / '.tools/toolchains/sqlite-3.53.2/include'),
                    '-DSQLite3_LIBRARY=' + str(ROOT / '.tools/toolchains/sqlite-3.53.2/lib_native/libsqlite3.a')])
                commands = job.strict_json((build / 'compile_commands.json').read_bytes())
                require(all(str(ROOT / package / 'include') not in row['command']
                    for package in PACKAGES for row in commands), 'Installed consumers cannot use checkout runtime headers')
                cache = (build / 'CMakeCache.txt').read_text()
                require([line.split('=', 1)[1] for line in cache.splitlines()
                    if line.startswith('teaql_cpp_DIR:')] == [str(config)], 'Resolve only the selected installed package')
                record['consumer_cache'] = cache
                run('build_installed_consumer', ['cmake', '--build', build, '--target', 'consumer', '--parallel', '1'])
                executable = build / 'consumer'
            record['binary_sha256'] = job.sha(executable.read_bytes())
            result = run('execute_consumer', [executable], cwd=owned)
            if 'actual' in baseline:
                actual = job.strict_json(result.stdout.encode())
                require(canonical(actual) == canonical(baseline['actual']), 'Complete consumer results differ from current native execution')
                record['actual'] = actual
            else:
                require(result.stdout == baseline['steps'][-1]['stdout'], 'The complete business workflow did not finish')
            if args.mode != 'modules':
                for label, version in [('old_target', '0.1.0'), ('unversioned_target', None)]:
                    negative = owned / label
                    negative.mkdir()
                    (negative / 'CMakeLists.txt').write_text(
                        'cmake_minimum_required(VERSION 4.4)\nproject(reject_runtime LANGUAGES CXX)\n'
                        'add_library(teaql::provider_sqlite INTERFACE IMPORTED)\n'
                        + ('set_property(TARGET teaql::provider_sqlite PROPERTY INTERFACE_TEAQL_CPP_VERSION '
                           + version + ')\n' if version else '')
                        + 'add_subdirectory(' + quoted(args.generated) + ' generated)\n')
                    run('reject_' + label, ['cmake', '-S', negative, '-B', owned / (label + '_build'),
                        '-G', 'Ninja', '-DCMAKE_TOOLCHAIN_FILE=' + str(ROOT / 'scripts/toolchains/clang_native.cmake'),
                        '-DCMAKE_MAKE_PROGRAM=' + str(ROOT / '.tools/toolchains/ninja-1.13.2/ninja')],
                        failure='Generated library requires teaql_cpp 0.2.0')
            require(production == current_sources() and job.sha(source.read_bytes()) == record['source_sha256']
                and job.sha(args.baseline.read_bytes()) == record['baseline_sha256']
                and job.sha(args.generation.read_bytes()) == record['generation_sha256']
                and job.file_manifest(args.generated) == parent['generated_sources'], 'Keep every actually executed input exact')
            record['owned_bytes_removed'] = sum(path.stat().st_size for path in owned.rglob('*') if path.is_file())
            record['complete'] = True
    except BaseException as error:
        record['error'] = type(error).__name__ + ': ' + str(error)
        raise
    finally:
        record['owned_directory_removed'] = owned is None or not owned.exists()
        save()
    print(json.dumps(dict(complete=True, mode=args.mode, owned_bytes_removed=record['owned_bytes_removed'])))


if __name__ == '__main__':
    main()
