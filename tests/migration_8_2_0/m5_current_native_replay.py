"""Replay current M5 diagnostic and optional-capability consumers without treating the selection as complete M5 acceptance."""
import argparse
import gzip
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import time
import xml.etree.ElementTree as ET

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_query_routing_preparation import inventory, properties
from module_factory_sources import current_sources

PREFIXES = ['runtime_logging', 'telemetry_activation', 'runtime_operation', 'sql_statement_telemetry', 'metadata_statement_factory', 'generated_list', 'generated_stream', 'diagnostic_capture_timing', 'stream_capture', 'transaction_stream', 'sql_diagnostic_privacy', 'http_capability', 'object_storage', 'standalone_logging', 'log_manager_lifecycle', 'human_sql_formatter', 'log_formatter_retained_contracts', 'shared_observation']


def target(row):
    command = row.get('command', [])
    if command and Path(command[0]).name.startswith('teaql_'):
        return Path(command[0]).name
    if '--cpp' in command:
        return Path(command[command.index('--cpp') + 1]).name
    return None


def select(document):
    rows = inventory(document)
    seeds = {name for name in rows if any(name == 'migration_8_2_0_' + prefix
        or name.startswith('migration_8_2_0_' + prefix + '_') for prefix in PREFIXES)}
    require(seeds and all(rows[name].get('command') for name in seeds),
            'The supported current build must expose every selected consumer command')
    targets = {target(rows[name]) for name in seeds} - {None}
    names = seeds
    baseline = BASE / 'm5_current_native_replay/report.json'
    require(digest(baseline) == 'dfbaa6eae89c530f72bed291ee970b284f5bc0c1e35fd5925dc4b1e29b0c0ce6',
            'Keep the exact prior 152-case selection receipt')
    prior = strict_json(baseline.read_text())
    expected_names = set(prior['selected_tests']) | {
        'migration_8_2_0_runtime_logging_constructor_' + str(index) for index in range(12)} | {
        'migration_8_2_0_shared_observation_' + mode + '_' + operation
        for mode in ['ordinary', 'optimized'] for operation in ['differential', 'controls']}
    expected_targets = set(prior['selected_targets']) | {
        'teaql_runtime_logger_constructors_8_2_0_tests', 'teaql_shared_observation_8_2_0_probe'}
    require(names == expected_names and targets == expected_targets
            and len(names) == 168 and len(targets) == 26,
            'Keep every prior diagnostic plus constructor and shared-observation consumer')
    require(not any('historical' in name or not name.startswith('migration_8_2_0_') for name in names),
            'Keep current kernel acceptance separate from historical observations')
    require(not any(properties(rows[name]).get('FIXTURES_REQUIRED') for name in names),
            'Review new fixture dependencies before claiming the current selection')
    return sorted(names), sorted(targets)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--record-directory', type=Path, required=True)
    args = parser.parse_args()
    evidence = args.record_directory.resolve()
    require(not evidence.exists(), 'Preserve the current M5 kernel replay')
    build = ROOT / 'build_native_current'
    require(build.is_dir() and not build.is_symlink() and shutil.disk_usage(ROOT).free > 20 * 1024**3,
            'Reuse the supported native build with sufficient free space')
    for name in ['CC', 'CXX']:
        require(Path(os.environ.get(name, '')).is_relative_to(ROOT / '.tools/toolchains'),
                'Activate the pinned compiler toolchain')
    freeze_path = BASE / 'module_factory_candidate.json'
    freeze = {'production_sha256': current_sources()}
    require(all(digest(ROOT / name) == checksum for name, checksum in freeze['production_sha256'].items()),
            'Current production changed since the Context source checkpoint')
    evidence.mkdir(parents=True)
    shutil.copyfile(Path(__file__), evidence / 'collector.py')
    record = {'schema': 'teaql.cpp.m5_current_native_replay.v1', 'complete': False,
        'scope': 'Complete selected current diagnostic and optional-capability consumer families; not full M5 requirement or M0-M7 acceptance',
        'source_freeze_sha256': digest(freeze_path), 'production_sha256': freeze['production_sha256'],
        'collector_sha256': digest(Path(__file__)), 'commands': [], 'prefixes': PREFIXES,
        'initial_free_bytes': shutil.disk_usage(ROOT).free, 'build_directory': str(build),
        'cache_environment': {name: os.environ.get(name) for name in ['CC', 'CXX', 'CARGO_TARGET_DIR', 'CMAKE_PREFIX_PATH']},
        'whole_stage_complete': False, 'whole_goal_complete': False}
    started = time.monotonic()

    def run(argv, label):
        with (evidence / (label + '.log')).open('w') as output:
            process = subprocess.run(argv, cwd=ROOT, env=dict(os.environ, PYTHONDONTWRITEBYTECODE='1'),
                                     stdout=output, stderr=subprocess.STDOUT)
        record['commands'].append({'argv': argv, 'exit_code': process.returncode,
            'log': label + '.log', 'log_sha256': digest(evidence / (label + '.log'))})
        require(process.returncode == 0, 'Current M5 replay command failed: ' + label)

    try:
        run(['cmake', '--preset', 'native'], 'configure')
        raw = subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'])
        document = strict_json(raw.decode())
        names, targets = select(document)
        record.update(selected_tests=names, selected_targets=targets)
        (evidence / 'prebuild_inventory.json.gz').write_bytes(gzip.compress(raw, mtime=0))
        run(['cmake', '--build', '--preset', 'native', '--target', *targets, '-j', '2'], 'build')
        raw = subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'])
        document = strict_json(raw.decode())
        require(select(document) == (names, targets), 'Keep the complete actual current consumer selection after linking')
        (evidence / 'complete_inventory.json.gz').write_bytes(gzip.compress(raw, mtime=0))
        rows = inventory(document)
        require(all(rows[name].get('command') for name in names), 'All current diagnostic programs must exist after linking')
        record['binaries'] = {name: {'sha256': digest(build / name), 'bytes': (build / name).stat().st_size} for name in targets}
        expression = '^(' + '|'.join(re.escape(name) for name in names) + ')$'
        run(['ctest', '--test-dir', str(build), '-R', expression, '--parallel', '2', '--output-on-failure',
             '--output-junit', str(evidence / 'results.xml')], 'tests')
        cases = list(ET.fromstring((evidence / 'results.xml').read_bytes()).iter('testcase'))
        require(sorted(case.get('name') for case in cases) == names and all(case.find('failure') is None
            and case.find('error') is None and case.find('skipped') is None for case in cases),
            'Every current selected diagnostic check must actually pass')
        shutil.copyfile(build / 'Testing/Temporary/LastTest.log', evidence / 'executed_commands.log')
        record['junit_sha256'] = digest(evidence / 'results.xml')
        record['executed_command_log_sha256'] = digest(evidence / 'executed_commands.log')
        record['passed'] = len(cases)
        record['complete'] = True
    finally:
        record['production_sources_unchanged'] = all(digest(ROOT / name) == checksum
            for name, checksum in freeze['production_sha256'].items())
        record['seconds'] = round(time.monotonic() - started, 2)
        record['final_free_bytes'] = shutil.disk_usage(ROOT).free
        record['stable_supported_build_retained'] = True
        record['build_directory_file_bytes'] = sum(path.stat().st_size for path in build.rglob('*')
            if path.is_file() and not path.is_symlink())
        (evidence / 'report.json').write_text(json.dumps(record, indent=2) + '\n')
    require(record['production_sources_unchanged'], 'The current diagnostic source changed during replay')
    print(json.dumps({'selected_current_m5_checks_passed': record['passed'],
        'selected_current_binaries': len(record['binaries']), 'whole_stage_complete': False}))


if __name__ == '__main__':
    main()
