"""Preserve and classify the actual failed full original native query invocation."""
import gzip
import json
from pathlib import Path
import re
import shlex
import xml.etree.ElementTree as ET

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
import historical_logging as original
from historical_inmemory import fixture_closure


def validate_partial_commands(contents, rows, buckets):
    entries = list(re.finditer(r'(?m)^\d+/\d+ Testing: ([^\n]+)\n\d+/\d+ Test: ([^\n]+)\nCommand: ([^\n]*)\n', contents))
    names = [entry[1] for entry in entries]
    selected = set(buckets['passed']) | set(buckets['failed']) | set(buckets['skipped'])
    require(len(entries) == len(set(names)) and set(names) == selected,
            'Every original named CTest log entry is required')
    for entry in entries:
        name = entry[1]
        require(entry[2] == name and shlex.split(entry[3]) ==
                ([''] if name in buckets['skipped'] else rows[name]['command']),
                'An original command or skipped placeholder differs: ' + name)


def outcome():
    evidence = BASE / 'historical_query_original_native'
    parent = strict_json((evidence / 'report.json').read_text())
    profile = strict_json((evidence / 'native/report.json').read_text())
    family = strict_json((BASE / 'historical_query_family_inventory.json').read_text())
    expected = next(row for row in family['profiles'] if row['preset'] == 'native')
    require(parent['status'] == 'failed' and type(parent['exit_code']) is int and parent['exit_code'] == 1
            and parent['cpp_commit'] == original.CPP and parent['runtime_commit'] == original.RUST
            and parent['generator_commit'] == original.GENERATOR,
            'Preserve the failed full original invocation and exact reference identities')
    require(all(parent[key] is True for key in ['production_sources_unchanged', 'checkpoint_clean',
        'nested_repositories_absent', 'worktree_removed', 'owned_directory_removed'])
        and profile['build_removed'] is True and not Path(parent['owned_directory']).exists(),
        'The failed original invocation must preserve source and complete owned cleanup')
    require(parent['production_source_sha256'] == original.expected_sources(),
            'The complete original production source map differs')
    commands = profile['commands']
    require(len(commands) == 3 and commands[0]['exit_code'] == commands[1]['exit_code'] == 0
            and type(commands[2]['exit_code']) is int and commands[2]['exit_code'] != 0
            and commands[1]['argv'] == ['cmake', '--build', '--preset', 'native', '--target',
                                      *expected['targets'], '-j', '4'],
            'The complete original observers must link before the failed CTest invocation')
    require(set(profile['binaries']) == set(expected['targets']) and len(profile['binaries']) == 239,
            'Preserve every successfully linked original observer identity')
    for command in commands:
        require(digest(evidence / 'native' / command['log']) == command['log_sha256'],
                'The actual original configure/build/test command log changed')
    inventory_path = evidence / 'native/complete_inventory.json.gz'
    require(digest(inventory_path) == profile['inventory_sha256'], 'The complete original registry changed')
    document = strict_json(gzip.decompress(inventory_path.read_bytes()).decode())
    rows = {row['name']: row for row in document['tests']}
    require(fixture_closure(document, expected['tests']) == expected['fixture_closure'],
            'Keep the complete original fixture execution boundary')
    cases = list(ET.fromstring((evidence / 'native/results.xml').read_bytes()).iter('testcase'))
    require(len(cases) == len({case.get('name') for case in cases}) == 382
            and sorted(case.get('name') for case in cases) == expected['fixture_closure'],
            'Every original selected/fixture result must remain')
    buckets = {'passed': [], 'failed': [], 'skipped': []}
    for case in cases:
        category = 'failed' if case.find('failure') is not None or case.find('error') is not None else 'skipped' if case.find('skipped') is not None else 'passed'
        buckets[category].append(case.get('name'))
    for names in buckets.values():
        names.sort()
    require([len(buckets[key]) for key in ['passed', 'failed', 'skipped']] == [358, 7, 17],
            'Do not turn the failed original invocation into a passing run')
    capture_dir = BASE / 'historical_query_native_failure_diagnostics'
    log = capture_dir / 'original_LastTest_fd.log'
    captured = strict_json((capture_dir / 'command_log_fd_report.json').read_text())
    require(digest(log) == captured['sha256'] and captured['original_runner_exited'] is True
            and captured['owned_source_directory_removed'] is True and log.stat().st_size == captured['final_bytes'],
            'The exact complete original outer CTest command log is required')
    validate_partial_commands(log.read_text(), rows, buckets)
    require(log.read_text().rstrip().endswith('End testing: Nov 25 20:36 CST'),
            'The retained outer CTest log is incomplete')
    supplement = strict_json((BASE / 'historical_query_original_native_location_supplement/report.json').read_text())
    require(all(profile['binaries'][name] == item for name, item in supplement['binaries'].items()),
            'Supplemental observers differ from the actual original successful build')
    return {'schema': 'teaql.cpp.historical_query_native_outcome.v1',
        'original_run_status': 'failed', 'outcomes': buckets, 'linked_original_targets': 239,
        'original_source_integrity_and_cleanup': True, 'complete_outer_command_log_retained': True,
        'command_log_has_empty_placeholders_for_skipped_tests': True,
        'skipped_commands_count_as_execution': False,
        'supplement_binary_identities_match_original_build': True,
        'parent_report_sha256': digest(evidence / 'report.json'),
        'profile_report_sha256': digest(evidence / 'native/report.json'),
        'junit_sha256': digest(evidence / 'native/results.xml'), 'command_log_sha256': digest(log),
        'original_owned_build_bytes_removed': profile['disposable_build_file_bytes'],
        'original_owned_source_and_audit_bytes_removed': parent['disposable_source_file_bytes'],
        'diagnostic_watcher_exit_code': 1,
        'diagnostic_watcher_failure': 'Owned tree disappeared during cleanup; the separately retained open command-log descriptor completed successfully',
        'remaining_full_helper_obligations': ['profile_public_cli_source_rust_parity', 'query_input_cli_source_rust_parity'],
        'complete_historical_execution_qualified': False, 'current_runtime_acceptance': False,
        'whole_stage_complete': False, 'whole_goal_complete': False}


if __name__ == '__main__':
    print(json.dumps(outcome(), indent=2))
