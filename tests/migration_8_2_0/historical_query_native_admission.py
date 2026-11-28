"""Consume the sealed complete native historical execution without starting builds."""
import argparse
import json
from pathlib import Path, PurePosixPath
import re

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from stream_capture_decision_contract import same

RECEIPT = BASE / 'historical_query_native_execution_qualification.json'
RECEIPT_SHA256 = 'b974dd180ac67f1e0bf6bc702898e0ea351ef881616b03f228900279bcec4fc4'


def pinned():
    require(digest(RECEIPT) == RECEIPT_SHA256, 'The qualified complete native execution receipt changed')
    return strict_json(RECEIPT.read_text())


def verify_artifacts(value, root=ROOT):
    files = value.get('artifact_sha256')
    require(type(files) is dict and len(files) == 113, 'Keep every qualified source and outcome artifact')
    for name, checksum in files.items():
        require(type(name) is str and name and not PurePosixPath(name).is_absolute()
                and str(PurePosixPath(name)) == name and '..' not in PurePosixPath(name).parts
                and type(checksum) is str and re.fullmatch('[0-9a-f]{64}', checksum),
                'Invalid qualified artifact identity')
        path = root / name
        require(path.is_file() and not path.is_symlink() and digest(path) == checksum,
                'A qualified original artifact changed: ' + name)


def validate(value, selected_test=None):
    expected = pinned()
    require(type(value) is dict and same(value, expected), 'The complete native original receipt differs')
    names = value['fixture_closure']
    require(len(names) == 384 and len(set(names)) == len(names) and len(value['targets']) == 245
            and value['complete_native_execution_qualified'] is True
            and value['initial_full_invocation'] == {'passed': 358, 'failed': 7, 'skipped': 17, 'status': 'failed'}
            and value['initial_failed_invocation_relabelled'] is False
            and value['single_successful_full_ctest_invocation'] is False
            and value['complete_module_execution_qualified'] is False
            and value['current_runtime_acceptance'] is False
            and value['whole_stage_complete'] is False and value['whole_goal_complete'] is False,
            'Keep full historical coverage distinct from its failed initial run and current acceptance')
    if selected_test is not None:
        require(type(selected_test) is str and selected_test in names,
                'Unknown or unexecuted original native query check')
    verify_artifacts(value)
    return {'original_native_checks': len(names), 'original_native_targets': len(value['targets']),
        'complete_composite_execution_qualified': True, 'initial_full_invocation_still_failed': True,
        'current_runtime_acceptance': False, 'whole_stage_complete': False, 'whole_goal_complete': False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check-test')
    args = parser.parse_args()
    print(json.dumps(validate(pinned(), args.check_test)))


if __name__ == '__main__':
    main()
