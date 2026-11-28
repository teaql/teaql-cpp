"""Consume sealed historical inherited executions without starting a compiler."""
import argparse
import json
from pathlib import Path, PurePosixPath
import re

from historical_inherited_business_contract import validate as validate_execution
from historical_query_inputs import ROOT, BASE, require, strict_json, digest

QUALIFICATION = BASE / 'm7_historical_inherited_original_qualification.json'
QUALIFICATION_SHA256 = '22e5b2281fc4489fb95386e10e8b3fe53ab359b678745fe62f142947ceab920d'
CONTRACT_SHA256 = '86cca5c1ad7dfffd4f0b2964f211ccbcd9130a47eb49075d9cce27ab86204eff'
CURRENT_MODULE_GUARD = 'module_source_contract_bindings'


def pinned():
    require(QUALIFICATION.is_file() and not QUALIFICATION.is_symlink()
            and digest(QUALIFICATION) == QUALIFICATION_SHA256,
            'Preserve the complete independently qualified historical frontends')
    contract = ROOT / 'tests/migration_8_2_0/historical_inherited_business_contract.py'
    require(digest(contract) == CONTRACT_SHA256, 'Keep the qualified original execution validator exact')
    value = strict_json(QUALIFICATION.read_text())
    require(value.get('schema') == 'teaql.cpp.historical_inherited_business_qualification.v1'
            and set(value.get('profiles', {})) == {'native', 'modules_native'}
            and all(value.get(key) is False for key in
                    ['current_runtime_acceptance', 'whole_stage_complete', 'whole_goal_complete']),
            'Historical receipts cannot replace current runtime acceptance')
    return value


def selected_names(profile):
    require(type(profile) is str and profile in ['native', 'modules_native'], 'Select a qualified frontend')
    return [name for name in pinned()['profiles'][profile]['fixture_closure']
            if name != CURRENT_MODULE_GUARD]


def verify_artifacts(profile, root=ROOT):
    require(type(profile) is str and profile in ['native', 'modules_native'], 'Select a qualified frontend')
    entry = pinned()['profiles'][profile]
    files = entry['artifact_sha256']
    require(type(files) is dict and len(files) == 15, 'Keep all original source/outcome artifacts')
    for name, checksum in files.items():
        require(type(name) is str and bool(name) and '\\' not in name and ':' not in name
                and '\0' not in name and not PurePosixPath(name).is_absolute()
                and str(PurePosixPath(name)) == name and '..' not in PurePosixPath(name).parts
                and type(checksum) is str and re.fullmatch('[0-9a-f]{64}', checksum),
                'Require canonical retained artifact identities')
        path = Path(root) / name
        require(path.is_file() and not path.is_symlink() and digest(path) == checksum,
                'A sealed historical inherited artifact changed: ' + name)


def validate(profile, selected_test=None):
    names = selected_names(profile)
    if selected_test is not None:
        require(type(selected_test) is str and selected_test in names,
                'Unknown, current or unexecuted historical inherited selection')
    verify_artifacts(profile)
    entry = pinned()['profiles'][profile]
    report = ROOT / entry['report']
    require(digest(report) == entry['report_sha256'], 'The complete original report changed')
    result = validate_execution(strict_json(report.read_text()), profile, report.parent,
                                origin_evidence=Path(entry['origin_evidence']),
                                origin_root=Path(entry['origin_root']))
    result['receipt_routable_checks'] = len(names)
    result['current_module_guard_receipt_route_allowed'] = False
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--profile', choices=['native', 'modules_native'], required=True)
    parser.add_argument('--check-test')
    args = parser.parse_args()
    print(json.dumps(validate(args.profile, args.check_test)))


if __name__ == '__main__':
    main()
