"""Record exact selected CTest closures after every required target has linked."""
import argparse
import gzip
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import xml.etree.ElementTree as ET
import m4_exit_inputs as c
import historical_inmemory as fixtures
from historical_logging_contract import validate_executed_commands

B = c.ROOT / 'measurements/migration/2026_11_23_rust_8_2_0'
DIRECT = {'native': ['teaql_finalized_consumers_8_2_0_tests',
            'teaql_finalized_consumers_8_2_0_probe',
            'teaql_finalized_dynamic_admission_8_2_0_tests',
            'teaql_shared_descriptors_8_2_0_tests',
            'teaql_shared_descriptors_8_2_0_probe',
            'teaql_meta_api_tests',
            'teaql_entity_query_tests',
            'teaql_generated_query_expression',
            'teaql_aggregation_plan_8_2_0_tests',
            'teaql_indexed_ledger_8_2_0_tests',
            'teaql_indexed_ledger_admission_8_2_0_tests',
            'teaql_indexed_ledger_8_2_0_probe',
            'teaql_indexed_mutation_values_8_2_0_tests',
            'teaql_indexed_mutation_values_8_2_0_probe',
            'teaql_mutation_model_api_tests',
            'teaql_core_tests',
            'teaql_sql_mutation_tests',
            'teaql_runtime_mutation_tests',
            'teaql_loaded_snapshot_cache_8_2_0_tests',
            'teaql_runtime_subtype_8_2_0_tests',
            'teaql_runtime_subtype_8_2_0_probe',
            'teaql_runtime_state_debug_8_2_0_probe',
            'teaql_inherited_graph_save_8_2_0_tests',
            'teaql_inherited_graph_differential_8_2_0_probe',
            'teaql_checker_mutation_8_2_0_tests',
            'teaql_joined_mutation_async_8_2_0_tests',
            'teaql_graph_recovery_8_2_0_tests',
            'teaql_mutation_policy_tests',
            'teaql_policy_model_tests',
            'teaql_dynamic_graph_save_tests',
            'teaql_dynamic_preflight_tests',
            'teaql_dynamic_ledger_tests',
            'teaql_dynamic_fields_tests',
            'teaql_graph_fix_tests',
            'teaql_save_preparation_tests',
            'teaql_ledger_plan_tests',
            'teaql_checker_tests',
            'teaql_checker_constructor_tests',
            'teaql_context_fix_scope_8_2_0_tests',
            'teaql_context_fix_service_8_2_0_tests',
            'teaql_scalar_admission_8_2_0_tests',
            'teaql_indexed_symbols_8_2_0_tests',
            'teaql_indexed_symbols_8_2_0_probe',
            'teaql_pending_dynamic_sqlite_8_2_0_tests'],
 'modules_native': ['modules/teaql_finalized_consumers_8_2_0_mixed_consumer',
                    'modules/teaql_shared_descriptors_8_2_0_mixed_consumer',
                    'modules/teaql_shared_descriptors_8_2_0_module_tests',
                    'modules/teaql_shared_descriptors_8_2_0_module_probe',
                    'modules/teaql_finalized_consumers_8_2_0_module_tests',
                    'modules/teaql_finalized_consumers_8_2_0_module_probe',
                    'modules/teaql_indexed_ledger_8_2_0_module_tests',
                    'modules/teaql_indexed_ledger_8_2_0_module_probe',
                    'modules/teaql_indexed_ledger_8_2_0_mixed_consumer',
                    'modules/teaql_indexed_mutation_values_8_2_0_module_tests',
                    'modules/teaql_indexed_mutation_values_8_2_0_module_probe',
                    'modules/teaql_indexed_mutation_values_8_2_0_mixed_consumer',
                    'modules/teaql_module_contracts',
                    'modules/teaql_indexed_symbols_8_2_0_module_tests',
                    'modules/teaql_indexed_symbols_8_2_0_module_probe',
                    'modules/teaql_indexed_symbols_8_2_0_mixed_consumer',
                    'modules/teaql_pending_dynamic_sqlite_8_2_0_mixed_tests'],
 'sanitize': ['teaql_finalized_consumers_8_2_0_tests',
              'teaql_finalized_consumers_8_2_0_probe',
              'teaql_finalized_dynamic_admission_8_2_0_tests',
              'teaql_shared_descriptors_8_2_0_tests',
              'teaql_shared_descriptors_8_2_0_probe',
              'teaql_dynamic_graph_save_tests',
              'teaql_dynamic_preflight_tests',
              'teaql_context_fix_scope_8_2_0_tests',
              'teaql_graph_fix_tests',
              'teaql_meta_api_tests',
              'teaql_indexed_ledger_8_2_0_tests',
              'teaql_indexed_ledger_admission_8_2_0_tests',
              'teaql_indexed_ledger_8_2_0_probe',
              'teaql_indexed_mutation_values_8_2_0_tests',
              'teaql_indexed_mutation_values_8_2_0_probe',
              'teaql_loaded_snapshot_cache_8_2_0_tests',
              'teaql_joined_mutation_async_8_2_0_tests',
              'teaql_checker_mutation_8_2_0_tests',
              'teaql_indexed_symbols_8_2_0_tests',
              'teaql_indexed_symbols_8_2_0_probe',
              'teaql_pending_dynamic_sqlite_8_2_0_tests']}



def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--profile', choices=list(DIRECT), required=True)
    args = parser.parse_args()
    profile = args.profile
    build = c.ROOT / {'native': 'build_native_current', 'modules_native': 'build_modules_native',
                     'sanitize': 'build_sanitize_current'}[profile]
    environment = dict(os.environ)
    environment['PYTHONDONTWRITEBYTECODE'] = '1'
    stem = B / ('m4_exit_' + profile)
    build_command = ['cmake', '--build', '--preset', profile, '--parallel', '4', '--target',
                     *[Path(name).name for name in DIRECT[profile]]]
    with stem.with_name(stem.name + '_build.log').open('w') as output:
        linked = subprocess.run(build_command, cwd=c.ROOT, env=environment,
                                stdout=output, stderr=subprocess.STDOUT)
    stem.with_name(stem.name + '_build_run.json').write_text(json.dumps({
        'command': build_command, 'exit_code': linked.returncode,
        'log_sha256': c.digest(stem.with_name(stem.name + '_build.log'))}, indent=2) + '\n')
    c.require(linked.returncode == 0, 'Selected build failed: ' + str(stem))
    c.require(all((build / name).is_file() for name in DIRECT[profile]), 'Every selected compiler/linker must finish first')
    raw = subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'])
    document = c.strict_json(raw.decode())
    tests = {row['name']: row for row in document['tests']}
    programs = {str(build / name) for name in DIRECT[profile]}
    selected = [name for name, row in tests.items() if row.get('command', [''])[0] in programs]
    prefixes = ['migration_8_2_0_indexed_symbols_', 'migration_8_2_0_pending_dynamic_sqlite_', 'migration_8_2_0_shared_descriptors_', 'migration_8_2_0_finalized_consumers_', 'migration_8_2_0_indexed_ledger_']
    if profile == 'native':
        prefixes += ['migration_8_2_0_indexed_mutation_values_', 'migration_8_2_0_runtime_state_debug_',
            'migration_8_2_0_runtime_subtype_', 'migration_8_2_0_inherited_graph_ordinary_',
            'migration_8_2_0_inherited_graph_optimized_']
    elif profile == 'modules_native':
        prefixes = ['module_migration_8_2_0_indexed_symbols_', 'module_migration_8_2_0_pending_dynamic_sqlite_', 'module_migration_8_2_0_shared_descriptors_', 'module_migration_8_2_0_finalized_consumers_', 'module_migration_8_2_0_indexed_ledger_', 'module_migration_8_2_0_indexed_mutation_values_']
    else:
        selected += ['migration_8_2_0_indexed_mutation_values_ordinary_compare']
    selected += [name for name in tests if name.startswith(tuple(prefixes))]
    selected = sorted(set(selected))
    c.require(set(selected) <= set(tests), 'Every selected test must exist')
    expected = fixtures.fixture_closure(document, selected)
    c.require(all(tests[name].get('command') for name in expected), 'Every selected test must have a linked command')
    parent = c.strict_json((B / 'dynamic_checker_source_freeze.json').read_text())
    sources = list(parent['production_sha256'])
    source_hashes = {name: c.digest(c.ROOT / name) for name in sources}
    c.require(source_hashes == parent['production_sha256'], 'M4 exit must preserve the qualified production implementation')
    binaries = set()
    for name in expected:
        command = tests[name]['command']
        possible = [command[0]]
        if '--cpp' in command:
            possible.append(command[command.index('--cpp') + 1])
        for item in possible:
            path = Path(item)
            if path.is_relative_to(build) and path.is_file():
                binaries.add(path)
    identities = {str(path.relative_to(c.ROOT)): {'sha256': c.digest(path), 'bytes': path.stat().st_size} for path in sorted(binaries)}
    stem = B / ('m4_exit_' + profile)
    inventory = stem.with_name(stem.name + '_inventory.json.gz')
    inventory.write_bytes(gzip.compress(raw, mtime=0))
    junit = stem.with_name(stem.name + '_results.xml')
    log = stem.with_name(stem.name + '_tests.log')
    command = ['ctest', '--test-dir', str(build), '-R', '^(' + '|'.join(re.escape(name) for name in selected) + ')$',
               '--parallel', '4', '--output-on-failure', '--output-junit', str(junit)]
    if profile == 'sanitize':
        environment['ASAN_OPTIONS'] = 'detect_leaks=0'
        environment['UBSAN_OPTIONS'] = 'halt_on_error=1'
    with log.open('w') as output:
        result = subprocess.run(command, cwd=c.ROOT, env=environment, stdout=output, stderr=subprocess.STDOUT)
    executed = stem.with_name(stem.name + '_LastTest.log')
    shutil.copyfile(build / 'Testing/Temporary/LastTest.log', executed)
    report = {'schema': 'teaql.cpp.m4_exit_profile.v1', 'profile': profile,
        'command': command, 'build_command': build_command, 'exit_code': result.returncode, 'selected': selected, 'expected_closure': expected,
        'production_sha256': source_hashes, 'tested_binary_sha256': identities,
        'sanitizer_leak_scanning': False, 'whole_stage_complete': False,
        'artifacts': {str(path.relative_to(c.ROOT)): c.digest(path) for path in [inventory, junit, log, executed]}}
    stem.with_name(stem.name + '_run.json').write_text(json.dumps(report, indent=2) + '\n')
    c.require(result.returncode == 0, 'Selected actual CTest execution failed: ' + str(log))
    rows = list(ET.parse(junit).iter('testcase'))
    c.require(sorted(row.get('name') for row in rows) == expected and all(not any(
        row.find(kind) is not None for kind in ['error', 'failure', 'skipped']) for row in rows),
        'Every selected check must actually execute without skips')
    validate_executed_commands(executed.read_text(), [tests[name]['command'] for name in expected])
    c.require(all(c.digest(c.ROOT / name) == sha for name, sha in source_hashes.items()), 'Production changed during execution')
    print(json.dumps({'profile': profile, 'passed': len(rows), 'binaries': len(identities)}))


if __name__ == '__main__':
    main()
