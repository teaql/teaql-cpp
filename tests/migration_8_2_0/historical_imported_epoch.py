"""Verify historical importing checks against their actual original module epochs."""
import argparse
import json
from pathlib import Path
import re
import xml.etree.ElementTree as ET

from historical_native_epoch import ROOT, checked_document, require

BASE = 'measurements/migration/2026_11_23_rust_8_2_0/'
REVIEW = BASE + 'm7_imported_test_epoch_review.json'
REVIEW_SHA256 = 'ed77b4d5681c9575b9a960c81e16de028464d6b41a55b51a27b1a0762f184e3d'
FULL = 'docs/parity/module_source_adapter_repaired_full_modules_5_0_6.json.gz'
FULL_SHA256 = 'fd4a44266dbfbf6205205a94d184650221ce40783c6ceb74080bd9e08ddae054'
NARROW = 'docs/parity/current_narrow_source_registration_execution_scoped_5_0_6.json.gz'
NARROW_SHA256 = '5dc0c50acc4e05e7ceaf56e3243d2dbc9fd24626d9935c6fff51a94cedd57450'
REFERENCES = {'teaql-rs': 'fe82a18982415f1746df9a2cf7c42f5e9abdc6d3',
              'teaql_code_gen': '45e1572c4956ca963410d8ea436ead3c8857087a'}
NARROW_TESTS = {'module_narrow_integer_codec_rust_parity',
                'module_narrow_integer_codec_source_contracts'}


def completed_cases(xml, names):
    cases = list(ET.fromstring(xml).iter('testcase'))
    require(len(cases) == len(names) and {case.get('name') for case in cases} == set(names),
            'Original importing JUnit and registration coverage differ')
    require(all(case.get('status') == 'run' and not any(case.find(tag) is not None
                for tag in ('failure', 'error', 'skipped')) for case in cases),
            'An original importing check did not execute successfully')


def validate_epochs(full, narrow, review):
    require(full['complete'] is True and full['inputs_unchanged'] is True
            and full['references_unchanged'] is True
            and full['references_before'] == full['references_after'] == REFERENCES
            and full['source_inputs_before'] == full['source_inputs_after']
            and len(full['source_inputs_before']) == 12005
            and full['binaries_before'] == full['binaries_after']
            and len(full['binaries_before']) == 633,
            'Require the complete unchanged original importing epoch')
    require(all(type(value) is dict and set(value) == {'path', 'sha256'}
                and type(value['path']) is str and bool(value['path'])
                and type(value['sha256']) is str and re.fullmatch('[0-9a-f]{64}', value['sha256'])
                for value in full['binaries_before'].values()),
            'Retain all original importing artifact identities')
    require(len(full['steps']) == 4 and all(type(step['exit_code']) is int
                and step['exit_code'] == 0 for step in full['steps']),
            'Require successful original build, registry, execution and no-work checks')
    original = {row['name']: row for row in full['registry']['tests']}
    require(len(original) == len(full['registry']['tests']) == 785,
            'Preserve the complete original importing registration')
    completed_cases(full['junit'], original)
    require(narrow['complete'] is True
            and narrow['references_before'] == narrow['references_after'] == REFERENCES
            and narrow['inputs_before'] == narrow['inputs_after']
            and len(narrow['inputs_before']) == 12135
            and narrow['imported_before'] == narrow['imported_after']
            and type(narrow['imported_before']) is str
            and re.fullmatch('[0-9a-f]{64}', narrow['imported_before'])
            and all(type(step['exit_code']) is int and step['exit_code'] == 0
                    for step in narrow['steps']),
            'Require the separate unchanged original narrow-codec execution')
    for mode in ('modules_native_0', 'modules_native_1'):
        names = narrow['selected'][mode]
        require(len(names) == 3 and set(names) == NARROW_TESTS | {'module_source_contract_bindings'},
                'Preserve both actual original narrow-codec closures')
        completed_cases(narrow['junit'][mode], names)
    entries = review['entries']
    require(review['complete_additional_importing_source_review'] is True
            and len(entries) == 888 and len({row['name'] for row in entries}) == 888,
            'Require the complete additional importing source review')
    qualified = {}
    for row in entries:
        if row['responsibility'] != 'historical_comparison_or_admission':
            continue
        name = row['name']
        is_narrow = name in NARROW_TESTS
        epoch, checksum = (NARROW, NARROW_SHA256) if is_narrow else (FULL, FULL_SHA256)
        hashes = narrow['inputs_before'] if is_narrow else full['source_inputs_before']
        authority = row['source_authority_sha256']
        require(name.startswith('module_') and re.fullmatch('[A-Za-z0-9_]+', name)
                and row['original_execution_passed'] is True
                and row['current_runtime_execution_claimed'] is False
                and row['original_epoch'] == epoch and row['original_epoch_sha256'] == checksum
                and type(authority) is dict and bool(authority)
                and all(hashes.get('runtime:' + path) == value for path, value in authority.items())
                and (is_narrow or name in original),
                'Historical importing source authority differs from its original execution: ' + name)
        qualified[name] = epoch
    require(len(qualified) == 158 and set(qualified) >= NARROW_TESTS,
            'Keep exactly the reviewed remaining importing responsibilities')
    return qualified


def qualified_epoch(root=ROOT):
    full = checked_document(root, FULL, FULL_SHA256)
    narrow = checked_document(root, NARROW, NARROW_SHA256)
    review = checked_document(root, REVIEW, REVIEW_SHA256)
    return validate_epochs(full, narrow, review)


def admit(check_test=None, root=ROOT):
    qualified = qualified_epoch(root)
    require(check_test is None or check_test in qualified,
            'Only a reviewed original importing check can use this historical evidence')
    return {'complete': True, 'historical_baseline': REFERENCES['teaql-rs'],
            'original_complete_importing_tests': 785,
            'separate_original_narrow_codecs': 2,
            'verified_historical_tests': 1 if check_test is not None else len(qualified),
            'selected_test': check_test, 'current_cpp_runtime_executed': False,
            'current_imported_runtime_executed': False,
            'current_rust_8_2_0_acceptance_claimed': False, 'whole_goal_complete': False}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--root', type=Path, default=ROOT)
    action = parser.add_mutually_exclusive_group()
    action.add_argument('--check-test')
    action.add_argument('--emit-cmake', action='store_true')
    args = parser.parse_args(argv)
    if args.emit_cmake:
        print('set(teaql_historical_epoch_importing_tests\n    '
              + '\n    '.join(sorted(qualified_epoch(args.root))) + '\n)')
    else:
        print(json.dumps(admit(args.check_test, args.root)))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
