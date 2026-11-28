"""Seal the complete actual original module execution, preserving collector diagnostics."""
import json
from pathlib import Path

from historical_query_inputs import ROOT, BASE, require, digest
import historical_query_module_execution as execution
from historical_query_complete_family import canonical


def main():
    path = BASE / 'historical_query_module_execution_qualification.json'
    require(not path.exists(), 'Preserve the qualified original module execution')
    result = execution.validate(execution.report())
    specification = next(row for row in canonical()['profiles'] if row['preset'] == 'modules_native')
    artifacts = {str(item.relative_to(ROOT)): digest(item) for item in sorted(execution.EVIDENCE.rglob('*'))
                 if item.is_file() and not item.is_symlink()}
    for name in ['historical_query_module_execution.py', 'historical_query_complete_family.py',
                 'historical_query_source_objects.py', 'historical_query_supplement_contract.py',
                 'historical_query_inputs.py', 'historical_logging.py', 'historical_inmemory.py',
                 'historical_logging_contract.py', 'historical_query_complete_module_replay.py',
                 'historical_query_qualify_module.py']:
        source = ROOT / 'tests/migration_8_2_0' / name
        artifacts[str(source.relative_to(ROOT))] = digest(source)
    value = {'schema': 'teaql.cpp.historical_query_module_execution_qualification.v1',
        'scope': 'Complete passed original module frontend and immutable actual-input provenance; collector diagnostics remain failed',
        'execution': result, 'targets': specification['targets'], 'selected_tests': specification['tests'],
        'fixture_closure': specification['fixture_closure'], 'artifact_sha256': dict(sorted(artifacts.items())),
        'current_runtime_acceptance': False, 'whole_stage_complete': False, 'whole_goal_complete': False}
    path.write_text(json.dumps(value, indent=2) + '\n')
    print(json.dumps({'complete_original_module_execution_qualified': True, 'original_checks': 296,
        'original_targets': 203, 'artifacts': len(artifacts), 'receipt_sha256': digest(path),
        'collector_postvalidation_failure_preserved': True, 'current_runtime_acceptance': False}))


if __name__ == '__main__':
    main()
