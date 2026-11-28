"""Replay current M3 kernel consumers without treating the selection as complete M3 acceptance."""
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

PREFIXES = ['inmemory_', 'statistical_plan_', 'statistical_sql_', 'statistical_execution_',
    'statistical_governance_', 'statistical_membership_', 'sqlite_statistical_kernels_',
    'sqlite_decimal_kernels_', 'sqlite_decimal_integration_', 'joined_inheritance_',
    'joined_mutation_', 'runtime_subtype_', 'inherited_graph_', 'runtime_state_debug_']


def target(row):
    command = row.get('command', [])
    if command and Path(command[0]).name.startswith('teaql_'):
        return Path(command[0]).name
    if '--cpp' in command:
        return Path(command[command.index('--cpp') + 1]).name
    return None


def select(document):
    rows = inventory(document)
    seeds = {name for name in rows if any(name.startswith('migration_8_2_0_' + prefix) for prefix in PREFIXES)}
    require(seeds, 'Current M3 consumer selection must be nonempty')
    targets = {target(rows[name]) for name in seeds} - {None}
    names = seeds | {name for name, row in rows.items() if target(row) in targets}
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
    require(not evidence.exists(), 'Preserve the current M3 kernel replay')
    build = ROOT / 'build_native_current'
    require(build.is_dir() and not build.is_symlink() and shutil.disk_usage(ROOT).free > 20 * 1024**3,
            'Reuse the supported native build with sufficient free space')
    for name in ['CC', 'CXX']:
        require(Path(os.environ.get(name, '')).is_relative_to(ROOT / '.tools/toolchains'),
                'Activate the pinned compiler toolchain')
    freeze_path = BASE / 'context_id_source_freeze.json'
    freeze = strict_json(freeze_path.read_text())
    require(all(digest(ROOT / name) == checksum for name, checksum in freeze['production_sha256'].items()),
            'Current production changed since the Context source checkpoint')
    evidence.mkdir(parents=True)
    shutil.copyfile(Path(__file__), evidence / 'collector.py')
    record = {'schema': 'teaql.cpp.m3_current_native_replay.v1', 'complete': False,
        'scope': 'Complete selected current kernel consumer families; not full M3 requirement or M0-M7 acceptance',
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
        require(process.returncode == 0, 'Current M3 replay command failed: ' + label)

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
        require(all(rows[name].get('command') for name in names), 'All current kernel programs must exist after linking')
        record['binaries'] = {name: {'sha256': digest(build / name), 'bytes': (build / name).stat().st_size} for name in targets}
        expression = '^(' + '|'.join(re.escape(name) for name in names) + ')$'
        run(['ctest', '--test-dir', str(build), '-R', expression, '--parallel', '2', '--output-on-failure',
             '--output-junit', str(evidence / 'results.xml')], 'tests')
        cases = list(ET.fromstring((evidence / 'results.xml').read_bytes()).iter('testcase'))
        require(sorted(case.get('name') for case in cases) == names and all(case.find('failure') is None
            and case.find('error') is None and case.find('skipped') is None for case in cases),
            'Every current selected kernel check must actually pass')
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
    require(record['production_sources_unchanged'], 'The current kernel source changed during replay')
    print(json.dumps({'selected_current_kernel_checks_passed': record['passed'],
        'selected_current_binaries': len(record['binaries']), 'whole_stage_complete': False}))


if __name__ == '__main__':
    main()
