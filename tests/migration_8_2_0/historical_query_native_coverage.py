"""Reconcile complete native historical coverage while retaining the initial failed invocation."""
import json
from pathlib import Path
import xml.etree.ElementTree as ET

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_query_complete_family import canonical as complete_family
from historical_query_native_outcome import outcome
from historical_query_supplement_contract import pinned_report, validate as validate_supplement
import historical_logging as helper


def passed_cases(path, names):
    cases = list(ET.fromstring(path.read_bytes()).iter('testcase'))
    require(len(cases) == len(set(case.get('name') for case in cases))
            and sorted(case.get('name') for case in cases) == sorted(names)
            and all(case.find('failure') is None and case.find('error') is None
                    and case.find('skipped') is None for case in cases),
            'Every required original supplemental check must pass without skips')
    return sorted(names)


def collect():
    family = complete_family()
    expected = next(row for row in family['profiles'] if row['preset'] == 'native')
    raw = outcome()
    require(raw['original_run_status'] == 'failed', 'Keep the actual original failed result')
    coverage = {name: ['historical_query_original_native/native/results.xml'] for name in raw['outcomes']['passed']}
    binaries = set()
    initial = strict_json((BASE / 'historical_query_original_native/native/report.json').read_text())
    binaries.update(initial['binaries'])
    supplemental = pinned_report()
    validate_supplement(supplemental)
    for name in supplemental['selected_tests']:
        coverage.setdefault(name, []).append('historical_query_original_native_location_supplement/report.json')
    control_path = BASE / 'historical_query_remaining_controls_original_location/report.json'
    control = strict_json(control_path.read_text())
    require(control['complete'] is True and type(control['exit_code']) is int and control['exit_code'] == 0
            and control['control_source_unchanged'] is True and control['control_rejections'] == 24
            and control['optimized_cli_controls'] == 5 and control['all_cli_controls_passed'] is True
            and control['owned_directory_removed'] is True and control['optimized_directory_removed'] is True,
            'The unchanged source-only corruption control must pass completely')
    coverage.setdefault('parity_remaining_corpus_source_controls', []).append(str(control_path.relative_to(BASE)))
    profile_dir = BASE / 'historical_query_original_profile_dependencies'
    profile = strict_json((profile_dir / 'report.json').read_text())
    require(profile['complete'] is True and all(profile[key] is True for key in ['production_sources_unchanged',
        'checkpoint_clean', 'nested_repositories_absent', 'worktree_removed', 'owned_directory_removed']),
        'The complete original debug profile execution and cleanup are required')
    require(all(step['exit_code'] == 0 and type(step['exit_code']) is int
                and digest(profile_dir / step['log']) == step['log_sha256'] for step in profile['commands']),
            'An original profile configure/build/test command failed or changed')
    for name in passed_cases(profile_dir / 'results.xml', ['parity_profile_public_cli_source_contracts',
                                                         'profile_public_cli_source_rust_parity']):
        coverage.setdefault(name, []).append('historical_query_original_profile_dependencies/results.xml')
    binaries.update(profile['binaries'])
    require(all(profile['binaries'][name] == item == initial['binaries'][name]
                for name, item in profile['reused_binaries'].items()), 'The reused original profile binaries differ')
    additional_dir = BASE / 'historical_query_additional_native'
    additional = strict_json((additional_dir / 'report.json').read_text())
    require(additional['complete'] is True and additional['production_sources_unchanged'] is True
            and all(additional[key] is True for key in ['checkpoint_clean', 'nested_repositories_absent',
                                                       'worktree_removed', 'owned_directory_removed']),
            'The original full query-input and additional adapter execution must pass')
    specification = additional['specification']
    helper.validate_profile(additional['profile'], specification, additional_dir / 'native')
    for name in passed_cases(additional_dir / 'native/results.xml', specification['fixture_closure']):
        coverage.setdefault(name, []).append('historical_query_additional_native/native/results.xml')
    binaries.update(additional['profile']['binaries'])
    require(sorted(coverage) == expected['fixture_closure'] and sorted(binaries) == expected['targets']
            and len(coverage) == 384 and len(binaries) == 245,
            'The complete native original family and helper dependency union is required')
    return {'schema': 'teaql.cpp.historical_query_native_coverage.v1',
        'scope': 'Executed native coverage across separately retained original invocations; not a single successful full CTest invocation',
        'initial_full_invocation': {'passed': 358, 'failed': 7, 'skipped': 17, 'status': 'failed'},
        'covered_original_checks': coverage, 'covered_original_targets': sorted(binaries),
        'coverage_reconciled': True, 'receipt_admission_complete': False,
        'complete_module_execution_qualified': False, 'current_runtime_acceptance': False,
        'whole_stage_complete': False, 'whole_goal_complete': False}


if __name__ == '__main__':
    print(json.dumps(collect(), indent=2))
