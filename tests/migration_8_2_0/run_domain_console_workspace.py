"""Qualify the complete graph workflow inside a real generated editable console."""
import argparse
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile

import console_graph_check as graph
from generated_library_contract import library_directory
from generated_graph_save_oracle import observations as original_observations
from query_metadata_observer_sources import current_sources
from run_generator_compiler import ROOT, load_worker
from service_source_package_binding import formal_inputs, validate_bridge

HERE = Path(__file__).resolve().parent
PROBE = ROOT / 'tests/parity/generated_graph_save_8_2_0_probe.cpp'
CORPUS = ROOT / 'tests/parity/generated_graph_save_corpus_8_2_0.json'
ORIGINAL = ROOT / 'tests/parity/generated_graph_save_8_2_0_original.rs'


def validate_records(console, console_worker, console_manifest, library, worker,
                     baseline, production, generation_path, generation_sha256):
    job = load_worker()
    graph.require(console.get('schema') == 'teaql.cpp.m6_current_compiler_probe.v1'
        and console.get('complete') is True and console.get('through_service') is True
        and console.get('scope') == 'cpp-app-console'
        and console.get('owned_directory_removed') is True
        and console.get('generated_sources') == console_manifest
        and console.get('model_sha256') == library['model_sha256']
        and console.get('compiler_source_package_sha256') == worker['model_sha256'],
        'Use a complete formal console for the identical graph model/package')
    graph.require(console_worker.get('complete') is True
        and console_worker.get('outcome') == 'resolved'
        and console_worker.get('owned_directory_removed') is True
        and console_worker.get('publication_directory_removed') is True
        and console_worker.get('source_format') == 'source_package'
        and console_worker.get('references_before') == console_worker.get('references_after')
        == worker['references_before']
        and console_worker.get('model_sha256') == worker['model_sha256']
        and console_worker.get('original_sources_before') == console_worker.get('original_sources_after')
        and console_worker.get('worker_sha256') == console.get('worker_sha256')
        == job.sha(Path(job.__file__).read_bytes())
        and {name.removeprefix('cpp_lib_core/'): checksum
             for name, checksum in console_manifest.items() if name.startswith('cpp_lib_core/')}
        == console_worker.get('cpp_sources'),
        'Preserve the formal compiler result and the complete console library manifest')
    graph.require(baseline.get('schema') == 'teaql.cpp.m6_generated_workflow.v1'
        and baseline.get('complete') is True and baseline.get('profile') == 'native'
        and baseline.get('owned_directory_removed') is True
        and baseline.get('generation_receipt') == str(generation_path)
        and baseline.get('generation_sha256') == generation_sha256
        and baseline.get('source') == str(PROBE)
        and baseline.get('source_sha256') == job.sha(PROBE.read_bytes())
        and baseline.get('oracle_source_sha256') == job.sha(ORIGINAL.read_bytes())
        and baseline.get('support_sources_sha256') == {
            str(CORPUS.relative_to(ROOT)): job.sha(CORPUS.read_bytes())}
        and baseline.get('production_sha256') == production,
        'Bind the exact current runtime, unchanged observer and complete native baseline')
    graph.compare_observations(baseline['actual'], baseline['expected'], CORPUS.read_text())


def read_inputs(args):
    job = load_worker()
    library, worker, _ = formal_inputs(args.library_generation, args.library)
    console = graph.strict_json(args.generation.read_bytes())
    console_worker_bytes = Path(console['worker_receipt']).read_bytes()
    console_worker = graph.strict_json(console_worker_bytes)
    graph.require(job.sha(console_worker_bytes) == console['worker_receipt_sha256'],
                  'The console worker receipt changed')
    graph.require(not args.workspace.is_symlink()
        and all(not path.is_symlink() for path in args.workspace.rglob('*')),
        'Use regular generated application sources')
    console_manifest = job.file_manifest(args.workspace)
    baseline = graph.strict_json(args.baseline.read_bytes())
    production = current_sources()
    validate_records(console, console_worker, console_manifest, library, worker, baseline,
                     production, args.library_generation, job.sha(args.library_generation.read_bytes()))
    binding = baseline['formal_service_binding']
    oracle_bytes = Path(baseline['oracle']).read_bytes()
    proof_bytes = Path(binding['proof']).read_bytes()
    graph.require(job.sha(oracle_bytes) == baseline['oracle_sha256'] == binding['oracle_sha256']
        and job.sha(proof_bytes) == binding['proof_sha256']
        and binding.get('original_result_rewritten') is False,
        'Preserve independent original observations and their exact source-package proof')
    validate_bridge(graph.strict_json(proof_bytes), library, worker, graph.strict_json(oracle_bytes),
                    oracle_bytes, args.library_generation.read_bytes())
    oracle = graph.strict_json(oracle_bytes)
    graph.compare_observations(baseline['actual'],
        original_observations(oracle, oracle, ORIGINAL.read_bytes()), CORPUS.read_text())
    for name, checksum in baseline['libraries'].items():
        graph.require(job.sha(Path(name).read_bytes()) == checksum,
                      'The selected native library changed: ' + name)
    for name, checksum in baseline['additional_production_sha256'].items():
        graph.require(job.sha((ROOT / name).read_bytes()) == checksum,
                      'A supplementary runtime owner changed: ' + name)
    return console, library, baseline, production


def parse_arguments():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for name in ['generation', 'workspace', 'library-generation', 'library', 'baseline', 'receipt']:
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--validate-only', action='store_true')
    args = parser.parse_args()
    for name, value in vars(args).items():
        if isinstance(value, Path):
            setattr(args, name, value.resolve())
    graph.require(not args.receipt.exists() and args.receipt.parent.is_dir(),
                  'Preserve previous console acceptance reports')
    return args


def main():
    args = parse_arguments()
    console, library, baseline, production = read_inputs(args)
    if args.validate_only:
        print('Validated formal domain workspace inputs; no build or execution claimed')
        return
    job = load_worker()
    graph.require(shutil.disk_usage(tempfile.gettempdir()).free >= 5 * 1024**3,
                  'The owned consumer needs five GiB of free temporary space')
    record = dict(schema='teaql.cpp.m6_domain_console_workspace.v1', complete=False,
        generation=str(args.generation), generation_sha256=job.sha(args.generation.read_bytes()),
        library_generation=str(args.library_generation),
        library_generation_sha256=job.sha(args.library_generation.read_bytes()),
        baseline=str(args.baseline), baseline_sha256=job.sha(args.baseline.read_bytes()),
        production_sha256=production, sources={}, steps=[], observations={},
        whole_stage_complete=False, whole_goal_complete=False)
    for path in [Path(__file__), HERE / 'console_graph_check.py', HERE / 'console_graph.cmake',
                 HERE / 'run_console_workspace.py', PROBE, CORPUS]:
        record['sources'][str(path.relative_to(ROOT))] = dict(
            sha256=job.sha(path.read_bytes()), source=path.read_text())

    def save():
        args.receipt.write_text(json.dumps(record, indent=2, allow_nan=False) + '\n')

    def run(label, argv, *, cwd=ROOT, refusal=None, expected=None):
        result = job.run_owned(argv, cwd=cwd,
            env=dict(os.environ, TEAQL_LOG_ENDPOINT=str(owned / 'runtime.log')), timeout=1200)
        record['steps'].append(dict(label=label, command=list(map(str, argv)), cwd=str(cwd),
            exit_code=result.returncode, stdout=result.stdout, stderr=result.stderr))
        save()
        if refusal is None:
            graph.require(result.returncode == 0, 'Domain console acceptance failed: ' + label)
        else:
            graph.require(result.returncode != 0 and refusal in result.stdout + result.stderr,
                          'Expected configuration refusal is absent: ' + label)
        if expected is not None:
            graph.require(result.stdout == expected, 'Unexpected console output: ' + label)
        return result

    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_domain_console_8_2_0_') as directory:
            owned = Path(directory)
            record['owned_directory'] = str(owned)
            app = owned / 'application'
            shutil.copytree(args.workspace, app)
            app_root = app / 'cpp_app_console'
            fixtures = app_root / 'tests/fixtures'
            fixtures.mkdir()
            shutil.copyfile(PROBE, app_root / 'tests/domain_graph.cpp')
            shutil.copyfile(CORPUS, fixtures / 'graph_cases.json')
            shutil.copyfile(HERE / 'console_graph_check.py', app_root / 'tests/console_graph_check.py')
            (fixtures / 'graph_expected.json').write_text(
                json.dumps(baseline['actual'], indent=2, ensure_ascii=False, allow_nan=False) + '\n')
            cmake = app_root / 'CMakeLists.txt'
            cmake.write_bytes(cmake.read_bytes() + b'\n' + (HERE / 'console_graph.cmake').read_bytes())
            business = app_root / 'src/business.hpp'
            business.write_bytes(business.read_bytes()
                + b'\n// Application-owned edit retained across library regeneration.\n')
            application_before = {name: value for name, value in job.file_manifest(app).items()
                                  if not name.startswith('cpp_lib_core/')}
            record['application_sources'] = {name: dict(sha256=checksum,
                source=(app / name).read_text()) for name, checksum in application_before.items()}
            shutil.rmtree(app / 'cpp_lib_core')
            shutil.copytree(args.library, app / 'cpp_lib_core')
            graph.require(application_before == {name: value for name, value in job.file_manifest(app).items()
                if not name.startswith('cpp_lib_core/')}, 'Library regeneration overwrote application edits')
            library_directory(app / 'cpp_lib_core', library['generated_sources'], current=True)
            marker = app / 'cpp_lib_core/lib/.agent-no-read.md'
            marker.unlink()
            marker_tool = app / 'tools/context_markers.py'
            run('missing_marker_rejected', [sys.executable, '-B', marker_tool, '--check'],
                refusal='Restore the generated implementation marker')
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
                run('reject_' + label, ['cmake', '-S', app, '-B', owned / label, *common, *extra], refusal=refusal)
            for mode, extra in [
                ('workspace', ['-DTEAQL_RUNTIME_SOURCE=' + str(ROOT)]),
                ('release', ['-Dteaql_cpp_DIR=' + str(owned / 'install/lib/cmake/teaql_cpp')])]:
                if mode == 'release':
                    run('install_candidate_runtime', ['cmake', '--install', ROOT / 'build_native_current',
                        '--prefix', owned / 'install'])
                    record['installed_sources'] = job.file_manifest(owned / 'install')
                build = owned / (mode + '_build')
                run('configure_' + mode, ['cmake', '-S', app, '-B', build, *common,
                    '-DTEAQL_RUNTIME_MODE=' + mode, *extra])
                selection = graph.strict_json((build / 'runtime_selection.json').read_bytes())
                if mode == 'workspace':
                    graph.require(selection['mode'] == mode and selection['source'] == str(ROOT)
                        and selection['runtime_version'] == '0.2.0' and type(selection['dirty']) is bool,
                        'The source consumer did not record its actual runtime origin')
                else:
                    graph.require(selection == dict(mode='release', runtime_version='0.2.0',
                        package_directory=str(owned / 'install/lib/cmake/teaql_cpp')),
                        'The installed consumer selected a different runtime package')
                record[mode + '_selection'] = selection
                run('build_' + mode, ['cmake', '--build', build, '--target',
                    'teaql_console', 'teaql_console_smoke', 'teaql_domain_graph', '--parallel', '4'])
                discovered = graph.strict_json(run('discover_' + mode,
                    ['ctest', '--test-dir', build, '--show-only=json-v1']).stdout)
                graph.require([test['name'] for test in discovered['tests']]
                    == ['teaql_console_smoke', 'teaql_domain_graph'],
                    'Discover exactly the smoke and complete application graph test')
                run('test_' + mode, ['ctest', '--test-dir', build, '--output-on-failure'])
                actual_bytes = (build / 'cpp_app_console/graph_actual.json').read_bytes()
                actual = graph.strict_json(actual_bytes)
                graph.compare_observations(actual, baseline['actual'], CORPUS.read_text())
                record['observations'][mode] = dict(actual=actual,
                    stdout_sha256=job.sha(actual_bytes), stdout=actual_bytes.decode(),
                    binary_sha256=job.sha((build / 'cpp_app_console/teaql_domain_graph').read_bytes()))
                run('run_' + mode + '_console', [build / 'cpp_app_console/teaql_console'], cwd=owned,
                    expected='1\nLoaded 1 entities\n')
            graph.require(production == current_sources(), 'Runtime sources changed during acceptance')
            graph.require(console['generated_sources'] == job.file_manifest(args.workspace)
                and library['generated_sources'] == job.file_manifest(args.library),
                'A retained generated source tree changed')
            graph.require(application_before == {name: value for name, value in job.file_manifest(app).items()
                if not name.startswith('cpp_lib_core/')}, 'Application sources changed during acceptance')
            record['owned_bytes_removed'] = sum(path.stat().st_size for path in owned.rglob('*') if path.is_file())
            record['complete'] = True
    except BaseException as error:
        record['error'] = type(error).__name__ + ': ' + str(error)
        raise
    finally:
        record['owned_directory_removed'] = owned is None or not owned.exists()
        save()
    print(json.dumps(dict(complete=True, modes=list(record['observations']),
                         graph_records_per_mode=12, owned_bytes_removed=record['owned_bytes_removed'])))


if __name__ == '__main__':
    main()
