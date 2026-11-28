"""Consume independently executed historical SQL query receipts without builds."""
import argparse
import json
from pathlib import Path
import xml.etree.ElementTree as ET

import historical_logging as original
from historical_logging_contract import validate_executed_commands
from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_sql_query_replay import CORPUS, SUPPORT, specification
from stream_capture_decision_contract import same

PINS = BASE / 'historical_sql_query_original_qualification.json'
PINS_SHA256 = '40c1fa050536cecb9f9a2fe5c7d4138ee48deb80ffd95cea47f63ce2f428d529'


def pinned():
    require(PINS.is_file() and not PINS.is_symlink() and digest(PINS) == PINS_SHA256,
            'The complete original SQL-query qualification is required')
    return strict_json(PINS.read_text())


def report(profile):
    require(profile in ['native', 'modules_native'], 'Use an explicit original frontend')
    pins = pinned()
    entry = pins['profiles'][profile]
    path = ROOT / entry['report']
    require(path.is_file() and not path.is_symlink() and digest(path) == entry['report_sha256'],
            'The independently executed original report changed')
    return strict_json(path.read_text())


def validate(value, profile, selected_test=None, root=ROOT):
    require(profile in ['native', 'modules_native'], 'Use an explicit original frontend')
    pins = pinned()
    entry = pins['profiles'][profile]
    require(type(value) is dict and same(value, report(profile)), 'The original SQL-query report differs')
    for name, checksum in entry['artifact_sha256'].items():
        relative = Path(name)
        require(not relative.is_absolute() and '..' not in relative.parts
            and str(relative) == name, 'A retained artifact needs a canonical repository path')
        path = root / name
        require(path.is_file() and not path.is_symlink() and digest(path) == checksum,
                'An original SQL-query artifact changed: ' + name)
    expected = specification(profile)
    require(value['schema'] == 'teaql.cpp.historical_sql_query_original.v1'
        and value['complete'] is True and value['cpp_commit'] == original.CPP
        and value['runtime_commit'] == original.RUST and value['generator_commit'] == original.GENERATOR
        and value['specification'] == expected and value['observations'] == 767
        and value['current_runtime_acceptance'] is False and value['whole_stage_complete'] is False
        and value['whole_goal_complete'] is False, 'Keep complete original and current acceptance separate')
    require(value['production_source_sha256'] == original.expected_sources()
        and value['support_sha256'] == {name: digest(ROOT / 'tests/migration_8_2_0' / name) for name in SUPPORT}
        and value['collector_sha256'] == digest(ROOT / 'tests/migration_8_2_0/historical_sql_query_replay.py'),
        'The original source inventory and collector must stay exact')
    require(all(value[key] is True for key in ['production_sources_unchanged', 'checkpoint_clean',
        'nested_repositories_absent', 'worktree_removed', 'owned_directory_removed']),
        'Original integrity and task-owned cleanup must be complete')
    require(value['corpus'] == CORPUS and value['corpus_sha256'] == digest(ROOT / CORPUS),
            'Use every unchanged original SQL-query input and expected outcome')
    evidence = root / Path(entry['report']).parent
    original.validate_profile(value['profile'], expected, evidence / profile)
    cases = list(ET.parse(evidence / profile / 'results.xml').getroot().iter('testcase'))
    require(len(cases) == len(expected['fixture_closure']) and all(case.find(tag) is None
        for case in cases for tag in ['failure', 'error', 'skipped']), 'Every original fixture must pass')
    inventory_path = evidence / profile / 'complete_inventory.json.gz'
    import gzip
    document = strict_json(gzip.decompress(inventory_path.read_bytes()).decode())
    tests = {row['name']: row for row in document['tests']}
    validate_executed_commands((evidence / profile / 'original_LastTest.log').read_text(),
        [tests[name]['command'] for name in expected['fixture_closure']])
    if selected_test is not None:
        require(type(selected_test) is str and selected_test in expected['tests'],
                'An unknown or unexecuted SQL-query test cannot consume this receipt')
    return {'profile': profile, 'original_checks': len(expected['fixture_closure']),
        'historical_observations': 767, 'current_runtime_acceptance': False,
        'whole_stage_complete': False, 'whole_goal_complete': False}


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--profile', choices=['native', 'modules_native'], required=True)
    parser.add_argument('--check-test')
    args = parser.parse_args()
    print(json.dumps(validate(report(args.profile), args.profile, args.check_test)))


if __name__ == '__main__':
    main()
