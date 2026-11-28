"""Consume the sealed complete module execution without rebuilding old observers."""
import argparse
import json
from pathlib import Path, PurePosixPath
import re

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from stream_capture_decision_contract import same

RECEIPT = BASE / 'historical_query_module_execution_qualification.json'
RECEIPT_SHA256 = 'cc0731c4363d638cc5542b856bc806ae51df9c6666beb1d7e1fb96255ebe588d'


def pinned():
    require(digest(RECEIPT) == RECEIPT_SHA256, 'The complete original module execution qualification changed')
    return strict_json(RECEIPT.read_text())


def verify_artifacts(value, root=ROOT):
    files = value.get('artifact_sha256')
    require(type(files) is dict and len(files) == 468, 'Keep every original module source/outcome artifact')
    for name, checksum in files.items():
        require(type(name) is str and name and not PurePosixPath(name).is_absolute()
                and str(PurePosixPath(name)) == name and '..' not in PurePosixPath(name).parts
                and type(checksum) is str and re.fullmatch('[0-9a-f]{64}', checksum),
                'Invalid qualified original module artifact')
        path = root / name
        require(path.is_file() and not path.is_symlink() and digest(path) == checksum,
                'A qualified original module artifact changed: ' + name)


def validate(value, selected_test=None):
    require(type(value) is dict and same(value, pinned()), 'Do not omit or relabel original module execution')
    result = value['execution']
    names = value['fixture_closure']
    require(len(names) == 296 and len(names) == len(set(names)) and len(value['targets']) == 203
            and result['original_module_checks'] == 296 and result['original_module_targets'] == 203
            and result['passed_frontend_execution_qualified'] is True
            and result['collector_status_still_failed'] is True
            and result['current_runtime_acceptance'] is False and value['current_runtime_acceptance'] is False
            and value['whole_stage_complete'] is False and value['whole_goal_complete'] is False,
            'Keep the passed frontend, failed collector and current runtime boundaries distinct')
    if selected_test is not None:
        require(type(selected_test) is str and selected_test in names, 'Unknown or unexecuted original module query check')
    verify_artifacts(value)
    return {'original_module_checks': 296, 'original_module_targets': 203,
        'complete_frontend_execution_qualified': True, 'collector_postvalidation_failure_preserved': True,
        'current_runtime_acceptance': False, 'whole_stage_complete': False, 'whole_goal_complete': False}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check-test')
    args = parser.parse_args()
    print(json.dumps(validate(pinned(), args.check_test)))
