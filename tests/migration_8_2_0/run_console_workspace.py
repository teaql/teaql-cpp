"""Build the actual editable console in explicit source and installed-package modes."""
import argparse
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile

from run_generator_compiler import ROOT, load_worker
from generated_library_contract import library_directory
from module_factory_sources import current_sources


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--generation', type=Path, required=True)
    parser.add_argument('--workspace', type=Path, required=True)
    parser.add_argument('--library-generation', type=Path, required=True)
    parser.add_argument('--library', type=Path, required=True)
    parser.add_argument('--receipt', type=Path, required=True)
    args = parser.parse_args()
    job = load_worker()
    generation, workspace, library_receipt, library, receipt = [path.resolve() for path in
        [args.generation, args.workspace, args.library_generation, args.library, args.receipt]]
    job.require(not receipt.exists() and receipt.parent.is_dir(), 'Preserve console acceptance reports')
    original = job.strict_json(generation.read_bytes())
    replacement = job.strict_json(library_receipt.read_bytes())
    job.require(original['complete'] is True and original['through_service'] is True
                and original['scope'] == 'cpp-app-console'
                and original['generated_sources'] == job.file_manifest(workspace),
                'Use actual configured console generation and its complete source tree')
    job.require(replacement['complete'] is True and replacement['through_service'] is True,
                'Library regeneration must come from a complete real configured compiler job')
    library_directory(library, replacement['generated_sources'], current=True)
    job.require(shutil.disk_usage(tempfile.gettempdir()).free >= 5 * 1024**3,
                'The owned source/package consumer needs five GiB of free temporary space')
    record = dict(schema='teaql.cpp.m6_console_workspace_acceptance.v1', complete=False,
        generation=str(generation), generation_sha256=job.sha(generation.read_bytes()),
        library_generation=str(library_receipt), library_generation_sha256=job.sha(library_receipt.read_bytes()),
        driver_source=Path(__file__).read_text(), production_sha256=current_sources(),
        runtime_cmake_sha256=job.sha((ROOT / 'CMakeLists.txt').read_bytes()),
        steps=[], whole_stage_complete=False, whole_goal_complete=False)

    def save():
        receipt.write_text(json.dumps(record, indent=2) + '\n')

    def run(label, argv, *, cwd=ROOT, failure=None, expected=None):
        result = job.run_owned(argv, cwd=cwd,
            env=dict(os.environ, TEAQL_LOG_ENDPOINT=str(owned / 'runtime.log')), timeout=1200)
        record['steps'].append(dict(label=label, command=list(map(str, argv)), cwd=str(cwd),
            exit_code=result.returncode, stdout=result.stdout, stderr=result.stderr))
        save()
        if failure is None:
            job.require(result.returncode == 0, 'Console acceptance failed: ' + label)
        else:
            job.require(result.returncode != 0 and failure in result.stdout + result.stderr,
                        'Required console configuration refusal is absent: ' + label)
        if expected is not None:
            job.require(result.stdout == expected, 'Unexpected console business result: ' + label)
        return result

    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_console_acceptance_8_2_0_') as directory:
            owned = Path(directory)
            app = owned / 'application'
            shutil.copytree(workspace, app)
            business = app / 'cpp_app_console/src/business.hpp'
            business.write_bytes(business.read_bytes() + b'\n// Application-owned edit retained across library regeneration.\n')
            application_before = {key: value for key, value in job.file_manifest(app).items()
                                  if not key.startswith('cpp_lib_core/')}
            shutil.rmtree(app / 'cpp_lib_core')
            shutil.copytree(library, app / 'cpp_lib_core')
            job.require(application_before == {key: value for key, value in job.file_manifest(app).items()
                        if not key.startswith('cpp_lib_core/')}, 'Library regeneration overwrote application edits')
            record['preserved_application_sources'] = application_before
            marker = app / 'cpp_lib_core/lib/.agent-no-read.md'
            marker.unlink()
            marker_tool = app / 'tools/context_markers.py'
            run('missing_marker_rejected', [sys.executable, '-B', marker_tool, '--check'],
                failure='Restore the generated implementation marker')
            run('restore_workspace_marker', [sys.executable, '-B', marker_tool, '--restore'])
            run('check_workspace_marker', [sys.executable, '-O', '-B', marker_tool, '--check'])
            common = ['-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Debug', '-DCMAKE_CXX_FLAGS_DEBUG=-g1',
                '-DCMAKE_TOOLCHAIN_FILE=' + str(ROOT / 'scripts/toolchains/clang_native.cmake'),
                '-DCMAKE_MAKE_PROGRAM=' + str(ROOT / '.tools/toolchains/ninja-1.13.2/ninja'),
                '-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF', '-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF',
                '-DSQLite3_INCLUDE_DIR=' + str(ROOT / '.tools/toolchains/sqlite-3.53.2/include'),
                '-DSQLite3_LIBRARY=' + str(ROOT / '.tools/toolchains/sqlite-3.53.2/lib_native/libsqlite3.a')]
            for label, extra, refusal in [
                ('missing_source', ['-DTEAQL_RUNTIME_MODE=workspace'], 'Workspace mode requires'),
                ('release_override', ['-DTEAQL_RUNTIME_MODE=release', '-DTEAQL_RUNTIME_SOURCE=' + str(ROOT)],
                 'Release mode forbids TEAQL_RUNTIME_SOURCE'),
                ('unknown_mode', ['-DTEAQL_RUNTIME_MODE=unknown'], 'TEAQL_RUNTIME_MODE must be workspace or release')]:
                run('reject_' + label, ['cmake', '-S', app, '-B', owned / label, *common, *extra], failure=refusal)
            source_build = owned / 'source_build'
            run('configure_source_workspace', ['cmake', '-S', app, '-B', source_build, *common,
                '-DTEAQL_RUNTIME_MODE=workspace', '-DTEAQL_RUNTIME_SOURCE=' + str(ROOT)])
            source_selection = job.strict_json((source_build / 'runtime_selection.json').read_bytes())
            job.require(source_selection['mode'] == 'workspace' and source_selection['source'] == str(ROOT)
                        and source_selection['runtime_version'] == '0.2.0'
                        and type(source_selection['dirty']) is bool,
                        'The source consumer did not record its selected runtime identity')
            record['source_selection'] = source_selection
            run('build_source_workspace', ['cmake', '--build', source_build, '--target',
                'teaql_console', 'teaql_console_smoke', '--parallel', '4'])
            discovered = job.strict_json(run('discover_source_tests', ['ctest', '--test-dir', source_build,
                '--show-only=json-v1']).stdout)
            job.require([test['name'] for test in discovered['tests']] == ['teaql_console_smoke'],
                        'Application verification must not register vendor runtime suites')
            run('test_source_workspace', ['ctest', '--test-dir', source_build, '--output-on-failure'])
            run('run_source_console', [source_build / 'cpp_app_console/teaql_console'], cwd=owned,
                expected='1\nLoaded 1 entities\n')
            prefix = owned / 'install'
            run('install_candidate_runtime', ['cmake', '--install', ROOT / 'build_native_current', '--prefix', prefix])
            record['installed_sources'] = job.file_manifest(prefix)
            release_build = owned / 'release_build'
            run('configure_package_workspace', ['cmake', '-S', app, '-B', release_build, *common,
                '-DTEAQL_RUNTIME_MODE=release', '-Dteaql_cpp_DIR=' + str(prefix / 'lib/cmake/teaql_cpp')])
            package_selection = job.strict_json((release_build / 'runtime_selection.json').read_bytes())
            job.require(package_selection == dict(mode='release', runtime_version='0.2.0',
                package_directory=str(prefix / 'lib/cmake/teaql_cpp')), 'The installed runtime origin differs')
            record['package_selection'] = package_selection
            run('build_package_workspace', ['cmake', '--build', release_build, '--target',
                'teaql_console', 'teaql_console_smoke', '--parallel', '2'])
            run('test_package_workspace', ['ctest', '--test-dir', release_build, '--output-on-failure'])
            run('run_package_console', [release_build / 'cpp_app_console/teaql_console'], cwd=owned,
                expected='1\nLoaded 1 entities\n')
            job.require(record['production_sha256'] == current_sources(), 'Runtime source changed during console acceptance')
            job.require(original['generated_sources'] == job.file_manifest(workspace), 'The retained generated workspace changed')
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
