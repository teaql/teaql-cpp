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
import indexed_mutation_values_inputs as c
import historical_inmemory as fixtures
from historical_logging_contract import validate_executed_commands

B = c.ROOT / 'measurements/migration/2026_11_23_rust_8_2_0'
DIRECT = {
    'native': ['teaql_indexed_mutation_values_8_2_0_tests', 'teaql_mutation_model_api_tests',
        'teaql_core_tests', 'teaql_core_aux_debug_tests', 'teaql_sql_mutation_tests',
        'teaql_runtime_mutation_tests', 'teaql_sqlite_decimal_integration_8_2_0_tests', 'teaql_loaded_snapshot_cache_8_2_0_tests',
        'teaql_runtime_subtype_8_2_0_tests', 'teaql_inherited_graph_save_8_2_0_tests',
        'teaql_checker_mutation_8_2_0_tests', 'teaql_joined_mutation_async_8_2_0_tests'],
    'modules_native': ['modules/teaql_indexed_mutation_values_8_2_0_module_tests',
        'modules/teaql_indexed_mutation_values_8_2_0_mixed_consumer', 'modules/teaql_module_contracts'],
    'sanitize': ['teaql_indexed_mutation_values_8_2_0_tests', 'teaql_mutation_model_api_tests',
        'teaql_loaded_snapshot_cache_8_2_0_tests', 'teaql_joined_mutation_async_8_2_0_tests']}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--profile', choices=list(DIRECT), required=True)
    args = parser.parse_args()
    profile = args.profile
    build = c.ROOT / {'native': 'build_native_current', 'modules_native': 'build_modules_native',
                     'sanitize': 'build_sanitize_current'}[profile]
    c.require(all((build / name).is_file() for name in DIRECT[profile]), 'Every selected compiler/linker must finish first')
    raw = subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'])
    document = c.strict_json(raw.decode())
    tests = {row['name']: row for row in document['tests']}
    programs = {str(build / name) for name in DIRECT[profile]}
    selected = [name for name, row in tests.items() if row.get('command', [''])[0] in programs]
    if profile == 'native':
        prefixes = ['migration_8_2_0_indexed_mutation_values_', 'migration_8_2_0_historical_mutation_values_',
            'migration_8_2_0_historical_logging_', 'migration_8_2_0_historical_entity_runtime_',
            'migration_8_2_0_runtime_state_debug_', 'migration_8_2_0_runtime_subtype_',
            'migration_8_2_0_inherited_graph_ordinary_', 'migration_8_2_0_inherited_graph_optimized_']
        selected += [name for name in tests if name.startswith(tuple(prefixes))]
        selected += ['mutation_debug_contracts', 'mutation_debug_rust_parity', 'mutation_model_api_rust_parity', 'core_mutation_boundaries_rust_parity']
    elif profile == 'modules_native':
        selected += [name for name in tests if name.startswith(('module_migration_8_2_0_indexed_mutation_values_',
            'migration_8_2_0_historical_mutation_values_', 'migration_8_2_0_historical_logging_',
            'migration_8_2_0_historical_entity_runtime_'))]
        selected += ['mutation_debug_contracts', 'mutation_debug_rust_parity', 'mutation_model_api_rust_parity', 'core_mutation_boundaries_rust_parity']
        selected += ['module_' + name for name in ['mutation_debug_contracts', 'mutation_debug_rust_parity',
                     'mutation_model_api_rust_parity', 'core_mutation_boundaries_rust_parity']]
    else:
        selected += ['migration_8_2_0_indexed_mutation_values_ordinary_compare']
    selected = sorted(set(selected))
    c.require(set(selected) <= set(tests), 'Every selected test must exist')
    expected = fixtures.fixture_closure(document, selected)
    c.require(all(tests[name].get('command') for name in expected), 'Every selected test must have a linked command')
    parent = c.strict_json((B / 'indexed_symbols_source_freeze.json').read_text())
    sources = list(parent['production_sha256']) + ['teaql_core/include/teaql/core/mutation_values.hpp', 'teaql_core/src/mutation_values.cpp']
    source_hashes = {name: c.digest(c.ROOT / name) for name in sources}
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
    stem = B / ('indexed_mutation_values_' + profile)
    inventory = stem.with_name(stem.name + '_inventory.json.gz')
    inventory.write_bytes(gzip.compress(raw, mtime=0))
    junit = stem.with_name(stem.name + '_results.xml')
    log = stem.with_name(stem.name + '_tests.log')
    command = ['ctest', '--test-dir', str(build), '-R', '^(' + '|'.join(re.escape(name) for name in selected) + ')$',
               '--parallel', '4', '--output-on-failure', '--output-junit', str(junit)]
    environment = dict(os.environ)
    if profile == 'sanitize':
        environment['ASAN_OPTIONS'] = 'detect_leaks=0'
    with log.open('w') as output:
        result = subprocess.run(command, cwd=c.ROOT, env=environment, stdout=output, stderr=subprocess.STDOUT)
    executed = stem.with_name(stem.name + '_LastTest.log')
    shutil.copyfile(build / 'Testing/Temporary/LastTest.log', executed)
    report = {'schema': 'teaql.cpp.indexed_mutation_values_profile.v1', 'profile': profile,
        'command': command, 'exit_code': result.returncode, 'selected': selected, 'expected_closure': expected,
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
