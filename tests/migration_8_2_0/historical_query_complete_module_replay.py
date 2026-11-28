"""Execute the expanded original module closure with complete source and failure capture."""
import argparse
import gzip
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

import historical_query_family as family
import historical_query_complete_family as complete_family
import historical_query_captured_frontend as captured
import historical_logging as helper
import historical_entity_runtime as audit
import historical_query_location as location
import historical_query_read_view as read_view
from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_logging_contract import validate_executed_commands
from stream_capture_decision_contract import same

SUPPORT = ['tests/migration_8_2_0/historical_query_module_replay.py',
           'tests/migration_8_2_0/historical_query_complete_family.py',
           'tests/migration_8_2_0/historical_query_captured_frontend.py',
           'tests/migration_8_2_0/historical_query_source_objects.py',
           'tests/migration_8_2_0/historical_query_family.py',
           'tests/migration_8_2_0/historical_query_inputs.py',
           'tests/migration_8_2_0/historical_query_location.py',
           'tests/migration_8_2_0/historical_query_read_view.py',
           'tests/migration_8_2_0/historical_logging.py',
           'tests/migration_8_2_0/historical_inmemory.py',
           'tests/migration_8_2_0/historical_entity_runtime.py']
LOCATION_SCRIPTS = [
    'tests/parity/compare_business_id_lookups_5_0_6.py',
    'scripts/archive_driver_provenance_5_0_6.py',
    'scripts/verify_corpus_source_contracts_hardened_5_0_6.py',
    'scripts/verify_declared_core_drivers_5_0_6.py',
    'scripts/verify_private_runtime_driver_contracts_hardened_5_0_6.py',
    'scripts/verify_entity_api_driver_contracts_hardened_5_0_6.py',
    'scripts/verify_remaining_corpus_source_contracts_hardened_5_0_6.py',
    'scripts/generated_driver_provenance_hardened_5_0_6.py',
    'scripts/model_driver_provenance_hardened_5_0_6.py',
    'scripts/private_key_classifier_driver_provenance_5_0_6.py',
    'scripts/runtime_protocol_driver_provenance_hardened_5_0_6.py',
    'scripts/runtime_bridge_driver_provenance_hardened_5_0_6.py',
    'scripts/custom_program_source_provenance_5_0_6.py',
    'scripts/composed_graph_cli_source_binding_5_0_6.py',
    'scripts/relation_analysis_cli_source_binding_5_0_6.py',
    'scripts/business_id_lookup_cli_source_binding_5_0_6.py',
    'tests/parity/verify_remaining_corpus_source_controls_hardened_5_0_6.py',
]


def specification(preset):
    value = complete_family.canonical()
    matches = [row for row in value['profiles'] if row['preset'] == preset]
    require(len(matches) == 1, 'The complete original frontend specification is required')
    return matches[0]


def original_digest(name):
    data = subprocess.check_output(['git', 'show', family.CPP + ':' + name], cwd=ROOT)
    import hashlib
    return hashlib.sha256(data).hexdigest()


def validate_reads(directory, checkout):
    paths = sorted(directory.glob('reads_*.json'))
    require(paths, 'Actual original Python reads must be recorded')
    tracked = set(helper.git(checkout, 'ls-files').splitlines())
    origin_inputs, checkout_inputs = {}, {}
    for path in paths:
        for name, checksum in strict_json(path.read_text()).items():
            source = Path(name)
            if source.is_relative_to(ROOT):
                relative = source.relative_to(ROOT)
                require((checkout / relative).is_file() and digest(checkout / relative) == checksum == digest(source),
                        'An origin-bound original reader consumed changed input: ' + str(relative))
                origin_inputs[str(relative)] = checksum
            else:
                relative = source.relative_to(checkout)
                require(str(relative) in tracked and digest(source) == checksum == original_digest(str(relative)),
                        'An original-checkout reader consumed untracked or changed input: ' + str(relative))
                checkout_inputs[str(relative)] = checksum
    require(set(LOCATION_SCRIPTS) <= set(origin_inputs), 'Location adapters must actually execute')
    return origin_inputs, checkout_inputs


def validate_report(value, preset, evidence, selected_test=None):
    expected = specification(preset)
    require(type(value) is dict and value.get('schema') == 'teaql.cpp.historical_query_complete_original_module.v1'
            and value.get('status') == 'passed' and type(value.get('exit_code')) is int
            and value['exit_code'] == 0 and value.get('preset') == preset,
            'Complete original query-family execution is required')
    require(value.get('cpp_commit') == family.CPP and value.get('runtime_commit') == helper.RUST
            and value.get('generator_commit') == helper.GENERATOR
            and value.get('runner_sha256') == digest(Path(__file__))
            and value.get('family_inventory_sha256') == digest(family.OUTPUT)
            and value.get('complete_family') == complete_family.canonical()
            and value.get('support_sha256') == {name: digest(ROOT / name) for name in SUPPORT},
            'Original query-family source identities differ')
    require(value.get('production_source_sha256') == helper.expected_sources(),
            'The complete original production source map differs')
    require(all(value.get(key) is True for key in ['production_sources_unchanged', 'checkpoint_clean',
        'nested_repositories_absent', 'worktree_removed', 'owned_directory_removed']),
        'Original source integrity or owned cleanup is incomplete')
    require(type(value.get('profile')) is dict, 'The complete original frontend record is required')
    helper.validate_profile(value['profile'], expected, evidence / preset)
    inventory = strict_json(gzip.decompress((evidence / preset / 'complete_inventory.json.gz').read_bytes()).decode())
    tests = {row['name']: row for row in inventory['tests']}
    executed = evidence / preset / 'original_LastTest.log'
    require(digest(executed) == value['profile']['executed_command_log_sha256'], 'Original command log changed')
    validate_executed_commands(executed.read_text(), [tests[name]['command'] for name in expected['fixture_closure']])
    require(value.get('executed_tests') == expected['fixture_closure']
            and value.get('whole_stage_complete') is False and value.get('whole_goal_complete') is False,
            'Keep historical execution distinct from current stage acceptance')
    origins, sources = value.get('audited_origin_input_sha256'), value.get('audited_checkout_input_sha256')
    require(type(origins) is dict and type(sources) is dict and sources
            and set(LOCATION_SCRIPTS) <= set(origins), 'Complete actual original read provenance is required')
    for name, checksum in origins.items():
        require(digest(ROOT / name) == checksum, 'An audited origin input changed: ' + name)
    for name, checksum in sources.items():
        require(original_digest(name) == checksum, 'An audited original source changed: ' + name)
    file_view = value.get('original_read_view')
    require(type(file_view) is dict and type(file_view.get('inputs')) is dict
            and set(file_view['inputs']).intersection(sources), 'The original read view must actually execute')
    for name, item in file_view['inputs'].items():
        require(item['sha256'] == original_digest(name)
                and item['path'] == str(Path(value['owned_directory']) / 'checkpoint' / name),
                'Original read-view sources differ')
    captured_inputs = value.get('retained_actual_input_audit_sha256')
    require(type(captured_inputs) is dict and captured_inputs
            and 'sitecustomize.py' in captured_inputs, 'Retain the original actual-input audit')
    for name, checksum in captured_inputs.items():
        require(type(name) is str and Path(name).name == name
                and digest(evidence / 'actual_input_audit' / name) == checksum,
                'The retained actual-input audit differs')
    raw_inputs = {}
    for name in captured_inputs:
        if name.startswith('reads_') and name.endswith('.json'):
            for source, checksum in strict_json((evidence / 'actual_input_audit' / name).read_text()).items():
                require(source not in raw_inputs or raw_inputs[source] == checksum,
                        'An actual original input changed between observer processes')
                raw_inputs[source] = checksum
    original_root = Path(value['owned_directory']) / 'checkpoint'
    expected_inputs = {str(ROOT / name): checksum for name, checksum in origins.items()}
    expected_inputs.update({str(original_root / name): checksum for name, checksum in sources.items()})
    require(raw_inputs == expected_inputs, 'Keep the complete recorded source-read inventory')
    if selected_test is not None:
        require(selected_test in expected['fixture_closure'], 'Unknown or unexecuted historical query check')
    return value


def preflight(checkout, evidence, expected, environment_include):
    """Check source-only fixture owners before compiling hundreds of original observers."""
    build = checkout / ('build_native_current' if expected['preset'] == 'native' else 'build_modules_native')
    directory = evidence / 'preflight'
    directory.mkdir()
    commands = []

    def run(argv, name):
        with (directory / name).open('w') as output:
            result = subprocess.run(argv, cwd=checkout, stdout=output, stderr=subprocess.STDOUT)
        commands.append({'argv': argv, 'exit_code': result.returncode, 'log': name,
                         'log_sha256': digest(directory / name)})
        require(result.returncode == 0, 'Original query source preflight failed: ' + str(directory / name))

    try:
        command = ['cmake', '--preset', expected['preset']]
        if expected['preset'] == 'native':
            command.append('-DCMAKE_PROJECT_TOP_LEVEL_INCLUDES=' + str(environment_include))
        run(command, 'configure.log')
        raw = subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'])
        inventory = strict_json(raw.decode())
        owners = [row['name'] for row in inventory['tests'] if row['name'] in expected['fixture_closure']
                  and family.properties(row).get('FIXTURES_SETUP') and row.get('command')
                  and not any(arg in row['command'] for arg in ['--ctest-build-dir', '--build-dir', '--cpp-build-dir'])]
        extra = 'module_parity_remaining_corpus_source_controls'
        require(extra in expected['fixture_closure'], 'Keep the module corruption-control preflight')
        owners.append(extra)
        require(owners, 'The original source-only fixture selection is empty')
        identity = (
            "import importlib.util, sys; from pathlib import Path; "
            "p=Path('tests/parity/compare_business_id_lookups_5_0_6.py').resolve(); "
            "sys.path.insert(0,str(p.parent)); "
            "s=importlib.util.spec_from_file_location('original_business_lookup_identity',p); "
            "m=importlib.util.module_from_spec(s); s.loader.exec_module(m); "
            "v=m.identity(); print({'baseline':v['baseline'],'source_identities':len(v['sources'])})"
        )
        run(['python3', '-B', '-c', identity], 'business_lookup_identity.log')
        run(['ctest', '--test-dir', str(build), '-R', '^(' + '|'.join(re.escape(name) for name in owners) + ')$',
             '--parallel', '4', '--output-on-failure', '--output-junit', str(directory / 'results.xml')], 'tests.log')
    finally:
        (directory / 'report.json').write_text(json.dumps({'commands': commands,
            'source_only_preflight_is_complete_family_execution': False}, indent=2) + '\n')
    return commands


def replay(preset, evidence):
    expected = specification(preset)
    require(not evidence.exists(), 'Original execution evidence is immutable')
    require(helper.git(ROOT, 'rev-parse', '0.1.0^{commit}') == family.CPP, 'The historical C++ tag moved')
    for directory, commit in [('.reference/teaql-rs', helper.RUST), ('.reference/teaql_code_gen', helper.GENERATOR)]:
        path = ROOT / directory
        require(helper.git(path, 'rev-parse', 'HEAD') == commit and not helper.git(path, 'status', '--porcelain'),
                'Exact clean historical references are required')
    require(shutil.disk_usage(ROOT).free > 20 * 1024**3, 'Original query families need owned build space')
    for name in ['CC', 'CXX']:
        require(os.environ.get(name) and Path(os.environ[name]).resolve().is_relative_to((ROOT / '.tools/toolchains').resolve()),
                'Activate the pinned development toolchain')
    evidence.mkdir(parents=True)
    report = {'schema': 'teaql.cpp.historical_query_complete_original_module.v1', 'preset': preset,
        'cpp_commit': family.CPP, 'runtime_commit': helper.RUST, 'generator_commit': helper.GENERATOR,
        'runner_sha256': digest(Path(__file__)), 'support_sha256': {name: digest(ROOT / name) for name in SUPPORT},
        'family_inventory_sha256': digest(family.OUTPUT), 'complete_family': complete_family.canonical(),
        'production_source_sha256': helper.expected_sources(),
        'whole_stage_complete': False, 'whole_goal_complete': False, 'initial_free_bytes': shutil.disk_usage(ROOT).free}
    for path in [Path(__file__), family.OUTPUT]:
        shutil.copyfile(path, evidence / path.name)
    for name in SUPPORT:
        destination = evidence / 'support' / name
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / name, destination)
    owned = Path(tempfile.mkdtemp(prefix='teaql_historical_queries_'))
    checkout = owned / 'checkpoint'
    report['owned_directory'] = str(owned)
    links, adapters, saved_environment = {}, {}, {}
    attached = False
    code = 1
    started = time.monotonic()
    try:
        with (evidence / 'checkout.log').open('w') as log:
            subprocess.run(['git', 'worktree', 'add', '--detach', str(checkout), family.CPP], cwd=ROOT,
                           stdout=log, stderr=subprocess.STDOUT, check=True)
        attached = True
        require(not helper.git(checkout, 'status', '--porcelain'), 'The original checkpoint must start clean')
        links[checkout / '.tools'] = ROOT / '.tools'
        (checkout / '.reference').mkdir()
        for name in ['teaql-rs', 'teaql_code_gen']:
            links[checkout / '.reference' / name] = ROOT / '.reference' / name
        for link, target in links.items():
            link.symlink_to(target, target_is_directory=True)
        for name in LOCATION_SCRIPTS:
            path = checkout / name
            require(digest(path) == digest(ROOT / name), 'A location adapter changed the original script bytes')
            adapters[name] = (path.read_bytes(), path.stat().st_mode)
            path.unlink()
            path.symlink_to(ROOT / name)
        registered = strict_json(gzip.decompress(
            (checkout / 'docs/parity/executed_helper_validation_registered_5_0_6.json.gz').read_bytes()).decode())
        working_directory = str(ROOT / 'build_native_current')
        commands = []
        for binding in registered['bindings']:
            observed = next(row['value'] for row in binding['properties'] if row['name'] == 'WORKING_DIRECTORY')
            require(observed == working_directory, 'The original auxiliary working directory changed')
            commands.append('set_tests_properties(' + binding['test'] +
                ' PROPERTIES WORKING_DIRECTORY [==[' + working_directory + ']==])')
        environment_include = owned / 'original_native_environment.cmake'
        environment_include.write_text('function(teaql_original_native_environment)\n' +
            '\n'.join(commands) + '\nendfunction()\ncmake_language(DEFER CALL teaql_original_native_environment)\n')
        shutil.copyfile(environment_include, evidence / environment_include.name)
        report['native_registration_environment'] = {'include_file': str(environment_include),
            'sha256': digest(environment_include), 'tests': [row['test'] for row in registered['bindings']],
            'working_directory': working_directory,
            'scope': 'The previously qualified three original auxiliary caller working directories; observer executables stay isolated'}
        directory, overrides = audit.install_auditor(owned, checkout)
        report['main_file_location_adapter'] = location.install(directory, checkout, ROOT)
        original_reads = {}
        for name in helper.git(checkout, 'ls-files').splitlines():
            source, current = checkout / name, ROOT / name
            if source.is_file() and (not current.is_file() or digest(source) != digest(current)):
                require(digest(source) == original_digest(name), 'Original read-view source changed')
                original_reads[name] = {'path': str(source), 'sha256': digest(source)}
        report['original_read_view'] = read_view.install(directory, ROOT, original_reads)
        saved_environment = {key: os.environ.get(key) for key in overrides}
        os.environ.update(overrides)
        report['observer_environment'] = overrides
        report['registration_preflight'] = preflight(checkout, evidence, expected, environment_include)
        report['profile'] = captured.execute_frontend(checkout, evidence / preset, expected)
        report['audited_origin_input_sha256'], report['audited_checkout_input_sha256'] = validate_reads(directory, checkout)
        report['main_file_location_records'] = [strict_json(path.read_text())
                                               for path in sorted(directory.glob('main_file_*.json'))]
        require(report['main_file_location_records'], 'The exact main-file adapter never executed')
        report['executed_tests'] = report['profile']['executed_tests']
        code = 0
    except BaseException as error:
        report['error'] = str(error)
        raise
    finally:
        directory = owned / 'audit'
        if directory.is_dir():
            raw_audit = evidence / 'actual_input_audit'
            raw_audit.mkdir(exist_ok=True)
            for path in directory.glob('*.json'):
                shutil.copyfile(path, raw_audit / path.name)
            if (directory / 'sitecustomize.py').is_file():
                shutil.copyfile(directory / 'sitecustomize.py', raw_audit / 'sitecustomize.py')
            report['retained_actual_input_audit_sha256'] = {
                path.name: digest(path) for path in sorted(raw_audit.iterdir()) if path.is_file()}
        profile_path = evidence / preset / 'report.json'
        if profile_path.is_file() and 'profile' not in report:
            report['profile'] = strict_json(profile_path.read_text())
        for key, value in saved_environment.items():
            if value is None:
                os.environ.pop(key, None)
            else:
                os.environ[key] = value
        for name, (data, mode) in adapters.items():
            path = checkout / name
            require(path.is_symlink() and path.resolve() == ROOT / name, 'Owned location adapter changed')
            path.unlink()
            path.write_bytes(data)
            path.chmod(mode)
        for link, target in links.items():
            if link.is_symlink() and link.resolve() == target.resolve():
                link.unlink()
        references = checkout / '.reference'
        if references.is_dir() and not any(references.iterdir()):
            references.rmdir()
        for build_name in ['build_native_current', 'build_modules_native']:
            build = checkout / build_name
            if build.is_dir() and not build.is_symlink():
                report.setdefault('remaining_owned_build_bytes_removed', {})[build_name] = sum(
                    path.stat().st_size for path in build.rglob('*') if path.is_file() and not path.is_symlink())
                shutil.rmtree(build)
        report['production_sources_unchanged'] = attached and all(digest(checkout / name) == sha
            for name, sha in report['production_source_sha256'].items())
        report['checkpoint_clean'] = attached and not helper.git(checkout, 'status', '--porcelain', '--untracked-files=all')
        report['nested_repositories_absent'] = attached and not any(path != checkout / '.git' for path in checkout.rglob('.git'))
        report['disposable_source_file_bytes'] = sum(path.stat().st_size for path in owned.rglob('*')
            if path.is_file() and not path.is_symlink())
        if report['production_sources_unchanged'] and report['checkpoint_clean'] and report['nested_repositories_absent']:
            subprocess.run(['git', 'worktree', 'remove', str(checkout)], cwd=ROOT, check=True)
        report['worktree_removed'] = not checkout.exists()
        if report['worktree_removed']:
            shutil.rmtree(owned)
        report['owned_directory_removed'] = not owned.exists()
        if not report['owned_directory_removed']:
            code = 1
        report.update(status='passed' if code == 0 else 'failed', exit_code=code,
                      seconds=round(time.monotonic() - started, 2), final_free_bytes=shutil.disk_usage(ROOT).free)
        (evidence / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    validate_report(report, preset, evidence)
    print(json.dumps({'preset': preset, 'passed': len(expected['fixture_closure']),
                      'binaries': len(expected['targets'])}))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', choices=['modules_native'], required=True)
    parser.add_argument('--record-directory', type=Path, required=True)
    parser.add_argument('--check-test')
    parser.add_argument('--reuse-checked', action='store_true')
    args = parser.parse_args()
    evidence = args.record_directory.resolve()
    if args.check_test is not None or (args.reuse_checked and (evidence / 'report.json').exists()):
        value = validate_report(strict_json((evidence / 'report.json').read_text()), args.profile, evidence, args.check_test)
        print(json.dumps({'preset': args.profile, 'executed': len(value['executed_tests'])}))
    else:
        replay(args.profile, evidence)


if __name__ == '__main__':
    main()
