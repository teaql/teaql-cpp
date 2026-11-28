"""Reject incomplete or relabelled native receipts and changed retained artifacts."""
import copy
import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import historical_query_native_admission as contract
from historical_query_inputs import ROOT, require


def controls():
    spec = importlib.util.spec_from_file_location('imported_native_query_admission', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    value = contract.pinned()
    variants = []
    for key in ['fixture_closure', 'selected_tests', 'targets', 'per_test_evidence',
                'production_source_sha256', 'artifact_sha256']:
        changed = copy.deepcopy(value)
        changed[key] = [] if isinstance(value[key], list) else {}
        variants.append(changed)
    for key in ['cpp_commit', 'runtime_commit', 'generator_commit']:
        changed = copy.deepcopy(value)
        changed[key] = '0' * 40
        variants.append(changed)
    for key in ['complete_native_execution_qualified', 'initial_failed_invocation_relabelled',
                'single_successful_full_ctest_invocation', 'complete_module_execution_qualified',
                'current_runtime_acceptance', 'whole_stage_complete', 'whole_goal_complete']:
        changed = copy.deepcopy(value)
        changed[key] = not changed[key]
        variants.append(changed)
    changed = copy.deepcopy(value)
    changed['complete_native_execution_qualified'] = 1
    variants.append(changed)
    changed = copy.deepcopy(value)
    changed['initial_full_invocation']['failed'] = 0
    variants.append(changed)
    changed = copy.deepcopy(value)
    changed['fixture_closure'].pop()
    variants.append(changed)
    changed = copy.deepcopy(value)
    changed['targets'].append('teaql_unexecuted_current_runtime')
    variants.append(changed)
    rejected = 0
    for module in [contract, imported]:
        module.validate(value, value['fixture_closure'][0])
        for candidate in variants:
            try:
                module.validate(candidate)
            except ValueError:
                rejected += 1
            else:
                raise ValueError('An incomplete or relabelled original receipt was admitted')
        for name in ['', 'module_' + value['fixture_closure'][0], 'migration_8_2_0_invented', 1, []]:
            try:
                module.validate(value, name)
            except ValueError:
                rejected += 1
            else:
                raise ValueError('An unknown or malformed original selection was admitted')
    with tempfile.TemporaryDirectory(prefix='teaql_native_query_admission_controls_') as directory:
        mirror = Path(directory)
        for name in value['artifact_sha256']:
            destination = mirror / name
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT / name, destination)
        for module in [contract, imported]:
            module.verify_artifacts(value, mirror)
        name = next(iter(value['artifact_sha256']))
        changed = mirror / name
        original = changed.read_bytes()
        for mutation in ['bytes', 'missing', 'symlink']:
            if mutation == 'bytes':
                changed.write_bytes(original + b'\nchanged retained evidence\n')
            elif mutation == 'missing':
                changed.unlink()
            else:
                changed.unlink()
                changed.symlink_to(ROOT / name)
            for module in [contract, imported]:
                try:
                    module.verify_artifacts(value, mirror)
                except ValueError:
                    rejected += 1
                else:
                    raise ValueError('Changed, missing or externally owned original evidence was admitted')
            if changed.is_symlink():
                changed.unlink()
            changed.write_bytes(original)
        for name in ['', 'module_unexecuted', 'migration_8_2_0_unexecuted']:
            result = subprocess.run([sys.executable, *(['-O'] if sys.flags.optimize else []), '-B',
                str(Path(contract.__file__)), '--check-test', name], cwd=ROOT,
                env=dict(os.environ, PYTHONDONTWRITEBYTECODE='1'), capture_output=True, text=True)
            require(result.returncode != 0 and 'Unknown or unexecuted' in result.stderr,
                    'The public CLI admitted an unexecuted selection')
        require(not any(path.name.startswith('build_') for path in mirror.rglob('*')),
                'Receipt consumption must never launch a build')
    return {'optimized': bool(sys.flags.optimize), 'direct_and_imported': True,
        'rejected_receipt_selection_and_artifact_corruptions': rejected,
        'invalid_cli_selections_rejected': 3, 'original_native_checks': 384,
        'original_native_targets': 245, 'owned_control_directory_removed': not Path(directory).exists(),
        'runtime_executed': False, 'current_runtime_acceptance': False, 'whole_stage_complete': False}


if __name__ == '__main__':
    print(json.dumps(controls(), indent=2))
