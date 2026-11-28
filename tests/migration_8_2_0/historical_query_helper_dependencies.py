"""Account for implicit executable dependencies of a complete historical CLI replay."""
import argparse
import copy
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import sys

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from stream_capture_decision_contract import same

CPP = '77652acb641c07a42546b4d90240b38bafd92e61'
FAMILY_SHA256 = 'cb1eab5629c380da203bc379281d6524664773c25a1312a928090b96345a18a3'
REGISTRY = 'tests/parity/profile_public_cli_source_contracts_5_0_6.json'
PROGRAM = 'scripts/profile_public_cli_source_provenance_5_0_6.py'


def canonical():
    path = BASE / 'historical_query_family_inventory.json'
    require(digest(path) == FAMILY_SHA256, 'Preserve the original 239-target family attempt')
    family = strict_json(path.read_text())
    registry = strict_json((ROOT / REGISTRY).read_text())
    for name in [REGISTRY, PROGRAM]:
        source = subprocess.check_output(['git', 'show', CPP + ':' + name], cwd=ROOT)
        require(hashlib.sha256(source).hexdigest() == digest(ROOT / name),
                'The complete original CLI dependency source changed')
    native = next(row for row in family['profiles'] if row['preset'] == 'native')
    require('profile_public_cli_source_rust_parity' in native['fixture_closure'],
            'The original full CLI was not selected')
    contracts = [row for row in registry['contracts'] if row['profile'] == 'debug']
    roles = {row['binary']: registry['native_roles'][row['binary']] for row in contracts}
    require(len(contracts) == len(roles) == 7 and roles == registry['native_roles'],
            'Preserve every original native debug profile contract')
    missing = sorted(set(roles.values()) - set(native['targets']))
    require(len(missing) == 4, 'The original implicit dependency gap changed')
    return {'schema': 'teaql.cpp.historical_query_helper_dependencies.v1',
        'cpp_commit': CPP, 'parent_family_sha256': FAMILY_SHA256,
        'registry_sha256': digest(ROOT / REGISTRY), 'program_sha256': digest(ROOT / PROGRAM),
        'owner': 'profile_public_cli_source_rust_parity', 'native_roles': roles,
        'additional_native_targets': missing,
        'complete_native_build_targets': sorted(set(native['targets']) | set(missing)),
        'native_tests': native['tests'], 'native_fixture_closure': native['fixture_closure'],
        'module_profile_unchanged': True, 'original_native_result_relabelled': False,
        'scope': 'Required build dependency closure; separate original execution is still required',
        'whole_stage_complete': False, 'whole_goal_complete': False}


def validate(value):
    require(same(value, canonical()), 'The complete original CLI dependency closure differs')
    return value


def controls():
    value = canonical()
    spec = importlib.util.spec_from_file_location('imported_original_helper_dependencies', Path(__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    corruptions = []
    for key in ['native_roles', 'additional_native_targets', 'complete_native_build_targets',
                'native_tests', 'native_fixture_closure']:
        changed = copy.deepcopy(value)
        changed[key] = {} if key == 'native_roles' else []
        corruptions.append(changed)
    for key in ['cpp_commit', 'parent_family_sha256', 'registry_sha256', 'program_sha256', 'owner']:
        changed = copy.deepcopy(value)
        changed[key] = 'unqualified'
        corruptions.append(changed)
    for key in ['original_native_result_relabelled', 'whole_stage_complete', 'whole_goal_complete']:
        changed = copy.deepcopy(value)
        changed[key] = True
        corruptions.append(changed)
    changed = copy.deepcopy(value)
    changed['module_profile_unchanged'] = False
    corruptions.append(changed)
    rejected = 0
    for module in [sys.modules[__name__], imported]:
        module.validate(value)
        for changed in corruptions:
            try:
                module.validate(changed)
            except ValueError:
                rejected += 1
            else:
                raise ValueError('An incomplete or relabelled original dependency closure was admitted')
    return {'direct_and_imported': True, 'corruptions_rejected': rejected,
            'optimized': bool(sys.flags.optimize), 'runtime_executed': False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--controls', action='store_true')
    args = parser.parse_args()
    print(json.dumps(controls() if args.controls else canonical(), indent=2))


if __name__ == '__main__':
    main()
