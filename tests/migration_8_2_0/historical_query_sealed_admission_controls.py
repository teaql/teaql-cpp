"""Check both read-only historical admission frontends against corrupt sealed evidence."""
import argparse
import copy
import importlib
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from historical_query_inputs import ROOT, require


def controls(profile):
    name = 'historical_query_native_admission' if profile == 'native' else 'historical_query_module_admission'
    contract = importlib.import_module(name)
    spec = importlib.util.spec_from_file_location('imported_sealed_query_admission', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    value = contract.pinned()
    variants = []
    for key in ['fixture_closure', 'selected_tests', 'targets', 'artifact_sha256']:
        changed = copy.deepcopy(value)
        changed[key] = [] if isinstance(value[key], list) else {}
        variants.append(changed)
    for key in ['current_runtime_acceptance', 'whole_stage_complete', 'whole_goal_complete']:
        changed = copy.deepcopy(value)
        changed[key] = True
        variants.append(changed)
    if profile == 'modules_native':
        for key in ['collector_status_still_failed', 'passed_frontend_execution_qualified']:
            changed = copy.deepcopy(value)
            changed['execution'][key] = False
            variants.append(changed)
    else:
        for key in ['initial_failed_invocation_relabelled', 'single_successful_full_ctest_invocation']:
            changed = copy.deepcopy(value)
            changed[key] = True
            variants.append(changed)
    artifact = next(iter(value['artifact_sha256']))
    changed = copy.deepcopy(value)
    changed['artifact_sha256'][artifact] = '0' * 64
    variants.append(changed)
    rejected = 0
    for module in [contract, imported]:
        module.validate(value, value['fixture_closure'][0])
        for candidate in variants:
            try:
                module.validate(candidate)
            except (ValueError, RuntimeError, OSError):
                rejected += 1
            else:
                raise ValueError('Changed complete source/execution evidence was admitted')
        for selection in ['', 'unexecuted', 'migration_8_2_0_current', [], 1]:
            try:
                module.validate(value, selection)
            except (ValueError, RuntimeError, OSError):
                rejected += 1
            else:
                raise ValueError('Unexecuted or malformed selected history was admitted')
    with tempfile.TemporaryDirectory(prefix='teaql_sealed_query_admission_controls_') as directory:
        mirror = Path(directory)
        for name in value['artifact_sha256']:
            path = mirror / name
            path.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT / name, path)
        for module in [contract, imported]:
            module.verify_artifacts(value, mirror)
        path = mirror / artifact
        body = path.read_bytes()
        for mode in ['bytes', 'missing', 'symlink']:
            path.unlink()
            if mode == 'bytes':
                path.write_bytes(body + b'\nchanged qualified history\n')
            elif mode == 'symlink':
                path.symlink_to(ROOT / artifact)
            for module in [contract, imported]:
                try:
                    module.verify_artifacts(value, mirror)
                except (ValueError, RuntimeError, OSError):
                    rejected += 1
                else:
                    raise ValueError('A changed, missing or externally owned artifact was admitted')
            if path.exists() or path.is_symlink():
                path.unlink()
            path.write_bytes(body)
    for selection in ['', 'unexecuted', 'migration_8_2_0_current']:
        result = subprocess.run([sys.executable, *(['-O'] if sys.flags.optimize else []), '-B',
            str(Path(contract.__file__)), '--check-test', selection], cwd=ROOT, text=True, capture_output=True)
        require(result.returncode != 0 and 'Unknown or unexecuted' in result.stderr,
                'The sealed original CLI admitted current or unexecuted work')
    return {'profile': profile, 'optimized': bool(sys.flags.optimize), 'direct_and_imported': True,
        'corruptions_rejected': rejected, 'invalid_cli_selections_rejected': 3,
        'qualified_original_checks': len(value['fixture_closure']), 'qualified_original_targets': len(value['targets']),
        'owned_control_directory_removed': not Path(directory).exists(), 'runtime_executed': False,
        'current_runtime_acceptance': False, 'whole_stage_complete': False}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', choices=['native', 'modules_native'], required=True)
    args = parser.parse_args()
    print(json.dumps(controls(args.profile), indent=2))
