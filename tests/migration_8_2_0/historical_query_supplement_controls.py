"""Reject incomplete, rehashed or relabelled original supplemental evidence."""
import copy
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from historical_query_inputs import require
import historical_query_supplement_contract as gate


def rejected(callback):
    try:
        callback()
    except (ValueError, TypeError, KeyError, OSError, RuntimeError):
        return
    raise ValueError('Corrupt original supplemental evidence was admitted')


def main():
    value = gate.pinned_report()
    spec = importlib.util.spec_from_file_location('imported_original_supplement_contract', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    changes = []
    for key in ['complete', 'owned_directory_removed']:
        changed = copy.deepcopy(value)
        changed[key] = False
        changes.append(changed)
    for key in ['whole_stage_complete', 'whole_goal_complete']:
        changed = copy.deepcopy(value)
        changed[key] = True
        changes.append(changed)
    for key in ['cpp_commit', 'runtime_commit', 'generator_commit', 'collector_sha256',
                'read_view_sha256', 'inventory_sha256', 'family_inventory_sha256',
                'command_view_sha256', 'original_checkout', 'owned_directory']:
        changed = copy.deepcopy(value)
        changed[key] = 'unqualified'
        changes.append(changed)
    for key in ['selected_tests', 'steps', 'command_location_records']:
        changed = copy.deepcopy(value)
        changed[key] = []
        changes.append(changed)
    for key in ['binaries', 'audited_inputs']:
        changed = copy.deepcopy(value)
        changed[key] = {}
        changes.append(changed)
    for kind in ['missing_step', 'duplicate_step', 'failed_step', 'boolean_exit', 'wrong_original_command',
                 'wrong_command', 'wrong_output', 'missing_binary', 'rehashed_source_view',
                 'rehashed_command_adapter', 'changed_audited_source', 'zero_lifecycle', 'partial_scope',
                 'missing_read_view_input']:
        changed = copy.deepcopy(value)
        if kind == 'missing_step':
            changed['steps'].pop()
        elif kind == 'duplicate_step':
            changed['steps'].append(copy.deepcopy(changed['steps'][0]))
        elif kind in ['failed_step', 'boolean_exit']:
            changed['steps'][0]['exit_code'] = 1 if kind == 'failed_step' else False
        elif kind in ['wrong_original_command', 'wrong_command']:
            changed['steps'][0]['original_argv' if kind == 'wrong_original_command' else 'argv'].append('--invented')
        elif kind == 'wrong_output':
            changed['steps'][0]['stdout_sha256'] = '0' * 64
        elif kind == 'missing_binary':
            changed['binaries'].pop(next(iter(changed['binaries'])))
        elif kind in ['rehashed_source_view', 'rehashed_command_adapter']:
            row = changed['read_view' if kind == 'rehashed_source_view' else 'command_location_adapter']
            row['source'] += '\n# changed adapter\n'
            row['source_sha256'] = hashlib.sha256(row['source'].encode()).hexdigest()
        elif kind == 'changed_audited_source':
            changed['audited_inputs'][next(iter(changed['audited_inputs']))] = '0' * 64
        elif kind == 'missing_read_view_input':
            changed['read_view']['inputs'].pop(next(iter(changed['read_view']['inputs'])))
        elif kind == 'zero_lifecycle':
            changed['owned_bytes_removed'] = 0
        else:
            changed['scope'] = 'Full original native and current runtime acceptance'
        changes.append(changed)
    rejections = 0
    for module in [gate, imported]:
        result = module.validate(value)
        require(result['separately_passed_checks'] == 21 and result['original_cpp_source_objects'] == 4286
                and result['original_rust_source_objects'] == 2 and result['full_parent_original_run_admitted'] is False
                and result['current_runtime_acceptance'] is False, 'Preserve the actual supplement boundary')
        for changed in changes:
            rejected(lambda: module.validate(changed))
            rejections += 1
        for selected in ['invented_query', 'migration_8_2_0_current_query', True]:
            rejected(lambda: module.validate(value, selected_test=selected))
            rejections += 1
    with tempfile.TemporaryDirectory(prefix='teaql_query_supplement_cli_controls_') as temporary:
        owned = Path(temporary)
        marker = owned / 'git_was_called'
        executable = owned / 'git'
        executable.write_text('#!/usr/bin/env python3\nfrom pathlib import Path\nPath(' + repr(str(marker)) + ').write_text("called")\nraise SystemExit(1)\n')
        executable.chmod(0o700)
        environment = dict(os.environ, PATH=str(owned) + os.pathsep + os.environ.get('PATH', ''),
                           PYTHONDONTWRITEBYTECODE='1')
        flags = ['-O'] if sys.flags.optimize else []
        for arguments in [['--record-directory', str(owned / 'unknown')], ['--check-test', 'invented_query']]:
            step = subprocess.run([sys.executable, '-B', *flags, str(Path(gate.__file__)), *arguments],
                                  env=environment, text=True, capture_output=True)
            require(step.returncode != 0 and not marker.exists(), 'Invalid supplemental CLI input queried source objects')
    require(not owned.exists(), 'Supplemental CLI controls retained disposable files')
    require(rejections == 72, 'The complete direct/imported supplemental controls are required')
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'direct_and_imported': True,
        'corruptions_rejected': rejections, 'invalid_cli_before_git': 2,
        'complete_21_check_supplement_validated': True, 'parent_and_current_acceptance_claims_rejected': True,
        'owned_outputs_removed': True}))


if __name__ == '__main__':
    main()
