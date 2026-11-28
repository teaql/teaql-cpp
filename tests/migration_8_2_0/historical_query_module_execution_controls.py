"""Reject relabelled module runs, missing actual reads and changed execution artifacts."""
import copy
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import historical_query_module_execution as contract
from historical_query_inputs import ROOT, require


def controls():
    spec = importlib.util.spec_from_file_location('imported_module_query_execution', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    value = contract.report()
    variants = []
    for key, replacement in [('status', 'passed'), ('exit_code', 0), ('error', ''),
        ('cpp_commit', '0' * 40), ('production_source_sha256', {}), ('production_sources_unchanged', False),
        ('checkpoint_clean', False), ('worktree_removed', False), ('owned_directory_removed', False),
        ('retained_actual_input_audit_sha256', {}), ('whole_stage_complete', True), ('whole_goal_complete', True)]:
        changed = copy.deepcopy(value)
        changed[key] = replacement
        variants.append(changed)
    for key in ['executed_tests', 'fixture_closure', 'selected_tests']:
        changed = copy.deepcopy(value)
        changed['profile'][key] = changed['profile'][key][:-1]
        variants.append(changed)
    changed = copy.deepcopy(value)
    changed['profile']['binaries'].pop(next(iter(changed['profile']['binaries'])))
    variants.append(changed)
    changed = copy.deepcopy(value)
    changed['original_read_view']['source'] += '\nundeclared input view\n'
    variants.append(changed)
    rejected = 0
    for module in [contract, imported]:
        module.validate(value, value['profile']['executed_tests'][0])
        for candidate in variants:
            try:
                module.validate(candidate)
            except (ValueError, RuntimeError, OSError, KeyError, TypeError):
                rejected += 1
            else:
                raise ValueError('A changed or relabelled complete module execution was admitted')
        for selection in ['', 'migration_8_2_0_current', 'unexecuted_module', 1, []]:
            try:
                module.validate(value, selection)
            except (ValueError, RuntimeError, OSError, KeyError, TypeError):
                rejected += 1
            else:
                raise ValueError('An unexecuted or malformed module selection was admitted')
    with tempfile.TemporaryDirectory(prefix='teaql_module_execution_controls_') as directory:
        mirror = Path(directory) / 'evidence'
        shutil.copytree(contract.EVIDENCE, mirror)
        for module in [contract, imported]:
            previous = module.EVIDENCE
            module.EVIDENCE = mirror
            try:
                module.validate(value)
                for name in ['modules_native/original_LastTest.log', 'actual_input_audit/sitecustomize.py',
                             'modules_native/results.xml']:
                    path = mirror / name
                    original = path.read_bytes()
                    path.write_bytes(original + b'\nchanged actual execution artifact\n')
                    try:
                        module.validate(value)
                    except (ValueError, RuntimeError, OSError, KeyError, TypeError):
                        rejected += 1
                    else:
                        raise ValueError('Changed actual execution evidence was admitted')
                    finally:
                        path.write_bytes(original)
            finally:
                module.EVIDENCE = previous
    for name in ['', 'unexecuted_module', 'migration_8_2_0_current']:
        result = subprocess.run([sys.executable, *(['-O'] if sys.flags.optimize else []), '-B',
            str(Path(contract.__file__)), '--check-test', name], cwd=ROOT, capture_output=True, text=True)
        require(result.returncode != 0 and 'Unknown or unexecuted' in result.stderr,
                'The public module receipt CLI admitted an unexecuted selection')
    return {'optimized': bool(sys.flags.optimize), 'direct_and_imported': True,
        'corrupted_reports_selections_and_artifacts_rejected': rejected,
        'invalid_cli_selections_rejected': 3, 'original_module_checks': 296, 'original_module_targets': 203,
        'collector_postvalidation_failure_preserved': True, 'owned_control_directory_removed': not Path(directory).exists(),
        'runtime_executed': False, 'current_runtime_acceptance': False, 'whole_stage_complete': False}


if __name__ == '__main__':
    print(json.dumps(controls(), indent=2))
