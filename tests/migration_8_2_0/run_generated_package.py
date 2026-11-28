"""Qualify the generated CMake boundary using an owned installed runtime consumer."""
import argparse
import json
import os
from pathlib import Path
import tempfile

from run_generator_compiler import ROOT, load_worker
from generated_library_contract import library_directory
from module_factory_sources import current_sources


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--generation', type=Path, required=True)
    parser.add_argument('--generated', type=Path, required=True)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--namespace', required=True)
    parser.add_argument('--expected', required=True)
    parser.add_argument('--receipt', type=Path, required=True)
    args = parser.parse_args()
    job = load_worker()
    generation, generated, source, receipt = [path.resolve() for path in
        [args.generation, args.generated, args.source, args.receipt]]
    job.require(not receipt.exists() and receipt.parent.is_dir(), 'Preserve package evidence')
    job.require(args.namespace.isascii() and args.namespace.isidentifier(), 'Canonical target required')
    emission = job.strict_json(generation.read_bytes())
    job.require(emission['complete'] is True and emission['owned_directory_removed'] is True,
                'Require complete generation and cleanup')
    library_directory(generated, emission['generated_sources'], current=True)
    record = dict(schema='teaql.cpp.m6_generated_package_consumer.v1', complete=False,
        generation=str(generation), generation_sha256=job.sha(generation.read_bytes()),
        source=str(source), source_sha256=job.sha(source.read_bytes()),
        driver_source=Path(__file__).read_text(), production_sha256=current_sources(),
        runtime_cmake_sha256=job.sha((ROOT / 'CMakeLists.txt').read_bytes()),
        steps=[], whole_stage_complete=False, whole_goal_complete=False)

    def save():
        receipt.write_text(json.dumps(record, indent=2) + '\n')

    def run(label, argv, *, failure=None):
        result = job.run_owned(argv, cwd=ROOT, env=dict(os.environ), timeout=600)
        record['steps'].append(dict(label=label, command=list(map(str, argv)),
            exit_code=result.returncode, stdout=result.stdout, stderr=result.stderr))
        save()
        if failure is None:
            job.require(result.returncode == 0, 'Package consumer failed: ' + label)
        else:
            job.require(result.returncode != 0 and failure in result.stdout + result.stderr,
                        'The incompatible runtime target did not reject before compilation')
        return result

    def quoted(path):
        text = str(path)
        job.require('"' not in text and ';' not in text and '\n' not in text, 'Simple owned CMake path required')
        return '"' + text + '"'

    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_generated_package_8_2_0_') as temporary:
            owned = Path(temporary)
            prefix, consumer, build = owned / 'install', owned / 'consumer', owned / 'build'
            consumer.mkdir()
            run('install_current_runtime', ['cmake', '--install', ROOT / 'build_native_current', '--prefix', prefix])
            record['installed_sources'] = job.file_manifest(prefix)
            config = prefix / 'lib/cmake/teaql_cpp'
            job.require(config.is_dir(), 'The actual installed runtime package is absent')
            (consumer / 'CMakeLists.txt').write_text(
                'cmake_minimum_required(VERSION 4.4)\nproject(generated_consumer LANGUAGES CXX)\n'
                'set(CMAKE_CXX_SCAN_FOR_MODULES OFF)\n'
                'add_subdirectory(' + quoted(generated) + ' domain)\n'
                'add_executable(generated_probe ' + quoted(source) + ')\n'
                'target_link_libraries(generated_probe PRIVATE ' + args.namespace + ')\n')
            common = ['-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Debug',
                '-DCMAKE_TOOLCHAIN_FILE=' + str(ROOT / 'scripts/toolchains/clang_native.cmake'),
                '-DCMAKE_MAKE_PROGRAM=' + str(ROOT / '.tools/toolchains/ninja-1.13.2/ninja'),
                '-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF', '-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF',
                '-DSQLite3_INCLUDE_DIR=' + str(ROOT / '.tools/toolchains/sqlite-3.53.2/include'),
                '-DSQLite3_LIBRARY=' + str(ROOT / '.tools/toolchains/sqlite-3.53.2/lib_native/libsqlite3.a')]
            run('configure_installed_generated_consumer', ['cmake', '-S', consumer, '-B', build,
                *common, '-Dteaql_cpp_DIR=' + str(config)])
            run('build_installed_generated_consumer', ['cmake', '--build', build, '--target', 'generated_probe', '--parallel', '1'])
            executable = build / 'generated_probe'
            record['binary_sha256'] = job.sha(executable.read_bytes())
            result = job.run_owned([str(executable)], cwd=owned,
                env=dict(os.environ, TEAQL_LOG_ENDPOINT=str(owned / 'runtime.log')), timeout=120)
            record['steps'].append(dict(label='execute_installed_generated_consumer', exit_code=result.returncode,
                stdout=result.stdout, stderr=result.stderr))
            save()
            job.require(result.returncode == 0 and result.stdout == args.expected + '\n',
                        'The installed generated business workflow did not finish')
            record['diagnostics'] = (owned / 'runtime.log').read_text() if (owned / 'runtime.log').is_file() else ''
            record['consumer_cache'] = (build / 'CMakeCache.txt').read_text()
            package_paths = [line.split('=', 1)[1] for line in record['consumer_cache'].splitlines()
                             if line.startswith('teaql_cpp_DIR:') and '=' in line]
            job.require(package_paths == [str(config)], 'The consumer resolved a different runtime package')
            for name, property in [('old_target', 'set_property(TARGET teaql::provider_sqlite PROPERTY INTERFACE_TEAQL_CPP_VERSION 0.1.0)\n'),
                                   ('unversioned_target', '')]:
                negative = owned / name
                negative.mkdir()
                (negative / 'CMakeLists.txt').write_text(
                    'cmake_minimum_required(VERSION 4.4)\nproject(reject_old_runtime LANGUAGES CXX)\n'
                    'add_library(teaql::provider_sqlite INTERFACE IMPORTED)\n' + property
                    + 'add_subdirectory(' + quoted(generated) + ' domain)\n')
                run('reject_' + name, ['cmake', '-S', negative, '-B', owned / (name + '_build'), *common],
                    failure='Generated library requires teaql_cpp 0.2.0')
            job.require(record['production_sha256'] == current_sources(), 'Runtime functions changed during package execution')
            record['owned_bytes_removed'] = sum(path.stat().st_size for path in owned.rglob('*') if path.is_file())
            record['complete'] = True
    except BaseException as error:
        record['error'] = type(error).__name__ + ': ' + str(error)
        raise
    finally:
        record['owned_directory_removed'] = owned is None or not owned.exists()
        save()


if __name__ == '__main__':
    main()
