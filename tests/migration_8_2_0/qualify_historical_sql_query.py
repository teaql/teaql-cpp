"""Seal the separate complete native/importing original SQL-query executions."""
import json
from pathlib import Path

import historical_logging as original
from historical_logging_contract import validate_executed_commands
from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_sql_query_replay import specification


def main():
    output = BASE / 'historical_sql_query_original_qualification.json'
    require(not output.exists(), 'Preserve the independently qualified original executions')
    value = {'schema': 'teaql.cpp.historical_sql_query_qualification.v1',
        'cpp_commit': original.CPP, 'runtime_commit': original.RUST, 'generator_commit': original.GENERATOR,
        'profiles': {}, 'current_runtime_acceptance': False,
        'whole_stage_complete': False, 'whole_goal_complete': False}
    for profile, directory in [('native', 'historical_sql_query_original_native'),
                               ('modules_native', 'historical_sql_query_original_modules')]:
        evidence = BASE / directory
        report_path = evidence / 'report.json'
        record = strict_json(report_path.read_text())
        expected = specification(profile)
        require(record['complete'] is True and record['specification'] == expected
            and record['cpp_commit'] == original.CPP and record['runtime_commit'] == original.RUST
            and record['generator_commit'] == original.GENERATOR
            and record['production_source_sha256'] == original.expected_sources()
            and all(record[key] is True for key in ['production_sources_unchanged', 'checkpoint_clean',
                'nested_repositories_absent', 'worktree_removed', 'owned_directory_removed'])
            and record['current_runtime_acceptance'] is False and record['whole_stage_complete'] is False
            and record['whole_goal_complete'] is False, 'The complete isolated original execution is required')
        original.validate_profile(record['profile'], expected, evidence / profile)
        import gzip
        inventory = strict_json(gzip.decompress((evidence / profile / 'complete_inventory.json.gz').read_bytes()).decode())
        tests = {row['name']: row for row in inventory['tests']}
        log = evidence / profile / 'original_LastTest.log'
        validate_executed_commands(log.read_text(), [tests[name]['command'] for name in expected['fixture_closure']])
        require('SQL query executor parity: 767/767 observations match' in log.read_text(),
                'The original comparator must execute every unchanged input')
        artifacts = {str(path.relative_to(ROOT)): digest(path) for path in sorted(evidence.rglob('*'))
            if path.is_file() and not path.is_symlink()}
        require(len(artifacts) == 11 and not any(path.is_symlink() for path in evidence.rglob('*')),
                'Retain all original command, source, JUnit and cleanup artifacts')
        prior = BASE / ('historical_query_complete_original_modules_native/modules_native/'
            'complete_inventory.json.gz' if profile == 'modules_native' else
            'historical_query_original_native/native/complete_inventory.json.gz')
        artifacts[str(prior.relative_to(ROOT))] = digest(prior)
        value['profiles'][profile] = {'report': str(report_path.relative_to(ROOT)),
            'report_sha256': digest(report_path), 'checks': len(expected['fixture_closure']),
            'observations': 767, 'artifact_sha256': artifacts}
    output.write_text(json.dumps(value, indent=2) + '\n')
    print(json.dumps({'qualification_sha256': digest(output),
        'native_checks': value['profiles']['native']['checks'],
        'module_checks': value['profiles']['modules_native']['checks']}))


if __name__ == '__main__':
    main()
