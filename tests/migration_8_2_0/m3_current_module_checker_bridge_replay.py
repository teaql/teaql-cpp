"""Execute the complete selected current M3 imports after pure inheritance and Checker bridge export repair."""
import argparse
import gzip
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import time

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_query_captured_frontend import run_command
from historical_inmemory import fixture_closure, validate_junit
from historical_logging_contract import validate_executed_commands
from m3_checker_bridge_export_transition import current_sources as qualified_sources

CONTRACT = ROOT / 'docs/parity/v8_2_0/m3_module_delivery_contracts.json'
IMPORTS = {
    'migration_8_2_0_inmemory_module_lookup': ('teaql_inmemory_8_2_0_module_lookup', ''),
    'module_migration_8_2_0_runtime_helper_import': ('teaql_runtime_helper_8_2_0_module_lookup', 'modules'),
    'module_migration_8_2_0_query_request_import': ('teaql_query_request_8_2_0_module_lookup', 'modules'),
    'module_migration_8_2_0_request_tree_import': ('teaql_request_tree_8_2_0_module_lookup', 'modules'),
    'module_migration_8_2_0_statistical_execution_import': ('teaql_statistical_execution_8_2_0_module_lookup', 'modules'),
    'module_migration_8_2_0_statistical_sql_import': ('teaql_statistical_sql_8_2_0_module_lookup', 'modules'),
    'module_migration_8_2_0_statistical_plan_import': ('teaql_statistical_plan_8_2_0_module_lookup', 'modules'),
    'module_migration_8_2_0_rollup_navigation_lifetime': ('teaql_rollup_navigation_lifetime_8_2_0_module_tests', 'modules'),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--record-directory', type=Path, required=True)
    args = parser.parse_args()
    evidence = args.record_directory.resolve()
    require(not evidence.exists(), 'Preserve the actual current module invocation')
    build = ROOT / 'build_modules_native'
    require(build.is_dir() and not build.is_symlink() and shutil.disk_usage(ROOT).free > 20 * 1024**3,
            'Reuse the supported module build with sufficient free space')
    for name in ['CC', 'CXX']:
        require(os.environ.get(name) and Path(os.environ[name]).resolve().is_relative_to(
            (ROOT / '.tools/toolchains').resolve()), 'Activate the pinned toolchain')
    specification = strict_json(CONTRACT.read_text())
    freeze = strict_json((BASE / 'context_id_source_freeze.json').read_text())
    current_production = qualified_sources()
    require(all(digest(ROOT / name) == checksum for name, checksum in current_production.items()),
            'Current production must retain the exact additive-export source transition')
    selected = sorted([row['name'] for row in specification['comparisons'] + specification['direct_tests']]
                      + list(IMPORTS))
    targets = {row['module_target']: 'modules' for row in specification['targets']}
    targets.update({target: directory for target, directory in IMPORTS.values()})
    require(len(selected) == 35 and len(targets) == 14, 'Keep the complete declared current module selection')
    evidence.mkdir(parents=True)
    shutil.copyfile(Path(__file__), evidence / 'collector.py')
    record = {'schema': 'teaql.cpp.m3_current_module_replay.v1', 'complete': False,
        'scope': 'Current M3 canonical import and existing request/statistical/navigation consumers; not installed or generated delivery',
        'collector_sha256': digest(Path(__file__)), 'contract_sha256': digest(CONTRACT),
        'selected_tests': selected, 'targets': targets, 'commands': [],
        'production_sha256': current_production, 'parent_production_function_bodies_preserved': True,
        'module_export_transition_sha256': digest(BASE / 'm3_checker_bridge_exports_qualification.json'),
        'whole_stage_complete': False,
        'whole_goal_complete': False, 'initial_free_bytes': shutil.disk_usage(ROOT).free}
    started = time.monotonic()

    def run(argv, name):
        step = run_command(argv, ROOT, evidence / (name + '.log'))
        record['commands'].append(step)
        require(type(step['exit_code']) is int and step['exit_code'] == 0,
                'Current module command failed: ' + name)

    try:
        run(['cmake', '--preset', 'modules_native'], 'configure')
        run(['python3', '-B', 'scripts/verify_module_consumers.py', '--build-dir', str(build)], 'canonical_bodies')
        run(['cmake', '--build', '--preset', 'modules_native', '--target', *sorted(targets), '-j', '1'], 'build')
        raw = subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'])
        (evidence / 'complete_inventory.json.gz').write_bytes(gzip.compress(raw, mtime=0))
        record['inventory_sha256'] = digest(evidence / 'complete_inventory.json.gz')
        document = strict_json(raw.decode())
        rows = {row['name']: row for row in document['tests']}
        record['fixture_closure'] = fixture_closure(document, selected)
        require(record['fixture_closure'] == selected and all(rows[name].get('command') for name in selected),
                'Review any new fixture dependency and link every actual import first')
        record['binaries'] = {target: {'sha256': digest(build / directory / target),
            'bytes': (build / directory / target).stat().st_size} for target, directory in targets.items()}
        expression = '^(' + '|'.join(re.escape(name) for name in selected) + ')$'
        run(['ctest', '--test-dir', str(build), '-R', expression, '--parallel', '2', '--output-on-failure',
             '--output-junit', str(evidence / 'results.xml')], 'tests')
        record['executed_tests'] = validate_junit(evidence / 'results.xml', selected)
        log = build / 'Testing/Temporary/LastTest.log'
        shutil.copyfile(log, evidence / 'executed_commands.log')
        record['executed_command_log_sha256'] = digest(evidence / 'executed_commands.log')
        record['junit_sha256'] = digest(evidence / 'results.xml')
        validate_executed_commands(log.read_text(), [rows[name]['command'] for name in selected])
        record['complete'] = True
    finally:
        record['production_sources_unchanged'] = all(digest(ROOT / name) == checksum
            for name, checksum in current_production.items())
        record['seconds'] = round(time.monotonic() - started, 2)
        record['final_free_bytes'] = shutil.disk_usage(ROOT).free
        record['stable_supported_build_retained'] = True
        record['build_directory_file_bytes'] = sum(path.stat().st_size for path in build.rglob('*')
            if path.is_file() and not path.is_symlink())
        (evidence / 'report.json').write_text(json.dumps(record, indent=2) + '\n')
    require(record['production_sources_unchanged'], 'Current production changed during module qualification')
    print(json.dumps({'current_module_checks_passed': len(record['executed_tests']),
        'current_module_binaries': len(record['binaries']), 'whole_stage_complete': False}))


if __name__ == '__main__':
    main()
