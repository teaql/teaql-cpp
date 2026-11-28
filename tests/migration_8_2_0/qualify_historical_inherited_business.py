"""Seal both complete original inherited Business-ID executions, without builds."""
import argparse
import json
from pathlib import Path

from historical_inherited_business_contract import CORPORA, validate
from historical_inherited_business_replay import SUPPORT, specification
from historical_query_inputs import ROOT, require, strict_json, digest


def qualify(directories, output):
    require(set(directories) == {'native', 'modules_native'},
            'Both actual original frontends must qualify together')
    require(not output.exists() and not output.is_symlink() and output.parent.is_dir(),
            'Preserve previous qualifications and use an existing output parent')
    value = {'schema': 'teaql.cpp.historical_inherited_business_qualification.v1',
             'profiles': {}, 'current_runtime_acceptance': False,
             'whole_stage_complete': False, 'whole_goal_complete': False}
    for profile in ['native', 'modules_native']:
        evidence = directories[profile].resolve()
        require(evidence.is_relative_to(ROOT), 'Retained execution needs a repository-relative identity')
        report = evidence / 'report.json'
        record = strict_json(report.read_text())
        result = validate(record, profile, evidence)
        artifacts = {str(path.relative_to(ROOT)): digest(path)
                     for path in evidence.rglob('*') if path.is_file()}
        require(len(artifacts) == 11 and not any(path.is_symlink() for path in evidence.rglob('*')),
                'Keep every original source, command, fixture, JUnit and cleanup artifact')
        inventory = ROOT / 'measurements/migration/2026_11_23_rust_8_2_0' / (
            'historical_query_complete_original_modules_native/modules_native/complete_inventory.json.gz'
            if profile == 'modules_native' else
            'historical_query_original_native/native/complete_inventory.json.gz')
        artifacts[str(inventory.relative_to(ROOT))] = digest(inventory)
        for name, _ in CORPORA:
            artifacts[name] = digest(ROOT / name)
        value['profiles'][profile] = {
            'report': str(report.relative_to(ROOT)), 'report_sha256': digest(report),
            'origin_root': str(ROOT), 'origin_evidence': str(evidence),
            'checks': result['original_checks'], 'historical_observations': 530,
            'fixture_closure': specification(profile)['fixture_closure'],
            'artifact_sha256': artifacts}
    value['validator_sha256'] = digest(ROOT / 'tests/migration_8_2_0/historical_inherited_business_contract.py')
    value['support_sha256'] = {name: digest(ROOT / 'tests/migration_8_2_0' / name) for name in SUPPORT}
    output.write_text(json.dumps(value, indent=2) + '\n')
    return {'qualification_sha256': digest(output),
            'native_checks': value['profiles']['native']['checks'],
            'module_checks': value['profiles']['modules_native']['checks'],
            'current_runtime_acceptance': False}


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--native-evidence', type=Path, required=True)
    parser.add_argument('--module-evidence', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    print(json.dumps(qualify({'native': args.native_evidence,
                              'modules_native': args.module_evidence}, args.output)))


if __name__ == '__main__':
    main()
