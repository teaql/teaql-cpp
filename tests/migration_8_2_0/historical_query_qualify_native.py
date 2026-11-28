"""Seal complete composite native historical execution after validating its original components."""
import json
from pathlib import Path
import shutil

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_query_native_coverage import collect
from historical_query_complete_family import canonical
from historical_query_source_objects import CPP, RUST
import historical_logging as original


def main():
    destination = BASE / 'historical_query_native_execution_qualification.json'
    require(not destination.exists(), 'Preserve the qualified original native execution')
    coverage = collect()
    specification = next(row for row in canonical()['profiles'] if row['preset'] == 'native')
    artifacts = {}
    directories = ['historical_query_original_native', 'historical_query_original_native_location_supplement',
        'historical_query_remaining_controls_original_location', 'historical_query_original_profile_dependencies',
        'historical_query_additional_native']
    for directory in directories:
        for path in sorted((BASE / directory).rglob('*')):
            require(not path.is_symlink(), 'Original retained evidence cannot depend on mutable symlinks')
            if path.is_file():
                artifacts[str(path.relative_to(ROOT))] = digest(path)
    files = [
        'historical_query_family_inventory.json', 'historical_query_complete_family_manifest.json',
        'historical_query_native_coverage.json', 'historical_query_native_outcome.json',
        'historical_query_native_failure_diagnostics/original_LastTest_fd.log',
        'historical_query_native_failure_diagnostics/command_log_fd_report.json']
    for name in files:
        path = BASE / name
        artifacts[str(path.relative_to(ROOT))] = digest(path)
    supports = [
        'historical_query_qualify_native.py', 'historical_query_native_coverage.py',
        'historical_query_native_outcome.py', 'historical_query_supplement_contract.py',
        'historical_query_complete_family.py', 'historical_query_family.py',
        'historical_query_source_objects.py', 'historical_query_command_view.py',
        'historical_query_routing_preparation.py', 'historical_query_inputs.py',
        'historical_logging.py', 'historical_inmemory.py', 'stream_capture_decision_contract.py']
    for name in supports:
        path = ROOT / 'tests/migration_8_2_0' / name
        artifacts[str(path.relative_to(ROOT))] = digest(path)
    record = {'schema': 'teaql.cpp.historical_query_native_execution_qualification.v1',
        'scope': 'Complete unchanged-source native historical coverage across separately retained invocations',
        'cpp_commit': CPP, 'runtime_commit': RUST, 'generator_commit': original.GENERATOR,
        'complete_native_execution_qualified': True, 'initial_full_invocation': coverage['initial_full_invocation'],
        'selected_tests': specification['tests'], 'fixture_closure': specification['fixture_closure'],
        'targets': specification['targets'], 'per_test_evidence': coverage['covered_original_checks'],
        'production_source_sha256': original.expected_sources(), 'artifact_sha256': dict(sorted(artifacts.items())),
        'initial_failed_invocation_relabelled': False, 'single_successful_full_ctest_invocation': False,
        'complete_module_execution_qualified': False, 'current_runtime_acceptance': False,
        'whole_stage_complete': False, 'whole_goal_complete': False}
    require(len(record['fixture_closure']) == 384 and len(record['targets']) == 245,
            'Keep every original query family and declared helper dependency')
    destination.write_text(json.dumps(record, indent=2) + '\n')
    print(json.dumps({'complete_native_execution_qualified': True, 'original_checks': 384,
        'original_targets': 245, 'artifact_count': len(artifacts), 'receipt_sha256': digest(destination),
        'current_runtime_acceptance': False, 'whole_stage_complete': False}))


if __name__ == '__main__':
    main()
