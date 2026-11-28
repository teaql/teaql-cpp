"""Exercise complete historical execution admission in ordinary or optimized Python."""
import argparse
import copy
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import historical_inherited_business_contract as direct
from historical_query_inputs import ROOT, require, strict_json, digest


def controls(profile, evidence):
    program = ROOT / 'tests/migration_8_2_0/historical_inherited_business_contract.py'
    spec = importlib.util.spec_from_file_location('independent_inherited_business_contract', program)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    value = strict_json((evidence / 'report.json').read_text())
    result = {'schema': 'teaql.cpp.historical_inherited_business_controls.v1',
              'complete': False, 'profile': profile, 'optimized': bool(sys.flags.optimize),
              'positive_checks': 0, 'imported_refusals': 0, 'cli_admissions': 0,
              'cli_refusals': 0, 'current_runtime_acceptance': False,
              'whole_stage_complete': False, 'whole_goal_complete': False}

    def reject(action):
        try:
            action()
        except (ValueError, KeyError, TypeError, FileNotFoundError):
            result['imported_refusals'] += 1
        else:
            raise RuntimeError('Corrupted historical inherited execution was admitted')

    changes = [
        lambda x: x.update(complete=False),
        lambda x: x.update(complete=1),
        lambda x: x.update(observations=529),
        lambda x: x.update(observations=True),
        lambda x: x.update(schema='unqualified'),
        lambda x: x.update(cpp_commit='0' * 40),
        lambda x: x.update(runtime_commit='0' * 40),
        lambda x: x.update(generator_commit='0' * 40),
        lambda x: x.update(adapted_source_only=False),
        lambda x: x.update(untouched_producer_acceptance=True),
        lambda x: x.update(current_runtime_acceptance=True),
        lambda x: x.update(whole_stage_complete=True),
        lambda x: x.update(whole_goal_complete=True),
        lambda x: x.update(production_sources_unchanged=False),
        lambda x: x.update(checkpoint_clean=False),
        lambda x: x.update(nested_repositories_absent=False),
        lambda x: x.update(worktree_removed=False),
        lambda x: x.update(owned_directory_removed=False),
        lambda x: x.update(owned_directory='/tmp/foreign_inherited_execution'),
        lambda x: x.update(collector_sha256='0' * 64),
        lambda x: x['support_sha256'].clear(),
        lambda x: x['production_source_sha256'].clear(),
        lambda x: x['specification']['tests'].pop(),
        lambda x: x['location_adapter'].update(original_source_unchanged=False),
        lambda x: x['location_adapter'].update(original_source_unchanged=1),
        lambda x: x['location_adapter'].update(adapter_source=''),
        lambda x: x['location_adapter'].update(after='/tmp/foreign_validator.py'),
        lambda x: x.update(location_records=[]),
        lambda x: x['location_records'][0].update(module='foreign_module'),
        lambda x: x['location_records'][0].update(original_source_unchanged=1),
        lambda x: x.update(actual_input_sha256={}),
        lambda x: x['actual_input_sha256'].update({'/tmp/foreign_input': '0' * 64}),
        lambda x: x['profile'].update(build_removed=False),
        lambda x: x['profile']['executed_tests'].pop(),
        lambda x: x['profile']['commands'][1]['argv'].append('--unqualified'),
        lambda x: x['profile']['commands'][2]['argv'].__setitem__(-1, '/tmp/wrong-results.xml'),
        lambda x: x['profile'].update(disposable_build_file_bytes=0),
    ]
    for module in [direct, imported]:
        module.validate(value, profile, evidence)
        result['positive_checks'] += 1
        for change in changes:
            bad = copy.deepcopy(value)
            change(bad)
            reject(lambda bad=bad: module.validate(bad, profile, evidence))
        for name in ['', 'invented_inherited_check', True, []]:
            reject(lambda name=name: module.validate(value, profile, evidence, name))
    with tempfile.TemporaryDirectory(prefix='teaql_inherited_contract_controls_') as temporary:
        mirror = Path(temporary) / 'evidence'
        shutil.copytree(evidence, mirror)
        for module in [direct, imported]:
            module.validate(value, profile, mirror, origin_evidence=evidence)
            result['positive_checks'] += 1
        selected = mirror / profile / 'original_LastTest.log'
        body = selected.read_bytes()
        for mutation in ['bytes', 'missing', 'symlink']:
            selected.unlink()
            if mutation == 'bytes':
                selected.write_bytes(body + b'\nchanged evidence\n')
            elif mutation == 'symlink':
                selected.symlink_to(evidence / profile / 'original_LastTest.log')
            for module in [direct, imported]:
                reject(lambda module=module: module.validate(
                    value, profile, mirror, origin_evidence=evidence))
            if selected.exists() or selected.is_symlink():
                selected.unlink()
            selected.write_bytes(body)
        result['owned_control_bytes_removed'] = sum(
            path.stat().st_size for path in mirror.rglob('*') if path.is_file())
    result['owned_directory_removed'] = not Path(temporary).exists()
    base = [sys.executable, '-B'] + (['-O'] if sys.flags.optimize else []) + [
        str(program), '--profile', profile, '--evidence', str(evidence)]
    name = ('module_' if profile == 'modules_native' else '') + 'inherited_business_extensions_rust_parity'
    for selection, success in [(name, True), ('invented_inherited_check', False)]:
        child = subprocess.run(base + ['--check-test', selection], cwd=ROOT,
                               capture_output=True, text=True)
        require((child.returncode == 0) is success, 'The actual historical CLI decision differs')
        if success:
            require(strict_json(child.stdout)['historical_observations'] == 530,
                    'The actual CLI must check the complete historical execution')
            result['cli_admissions'] += 1
        else:
            require('Unknown or unexecuted historical inherited check' in child.stderr,
                    'The invalid CLI must fail for its intended selection')
            result['cli_refusals'] += 1
    result.update(complete=True, contract_sha256=digest(program))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--profile', choices=['native', 'modules_native'], required=True)
    parser.add_argument('--evidence', type=Path, required=True)
    parser.add_argument('--record', type=Path, required=True)
    args = parser.parse_args()
    require(not args.record.exists(), 'Preserve prior admission control results')
    result = controls(args.profile, args.evidence.resolve())
    args.record.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result))


if __name__ == '__main__':
    main()
