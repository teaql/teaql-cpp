"""Complete the original family with declared adapter consumers and implicit profile roles."""
import argparse
import copy
import gzip
import importlib.util
import json
from pathlib import Path
import sys

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_query_source_objects import hashes
from historical_inmemory import fixture_closure
from stream_capture_decision_contract import same

PARENT_SHA256 = 'cb1eab5629c380da203bc379281d6524664773c25a1312a928090b96345a18a3'


def canonical():
    parent = BASE / 'historical_query_family_inventory.json'
    require(digest(parent) == PARENT_SHA256, 'Preserve the original complete-family attempt')
    value = strict_json(parent.read_text())
    names = ['tests/parity/query_input_cli_source_contracts_5_0_6.json',
             'tests/parity/profile_public_cli_source_contracts_5_0_6.json']
    original = hashes(names)
    require(all(digest(ROOT / name) == original[name] for name in names), 'The original full CLI registries differ')
    query, profile = [strict_json((ROOT / name).read_text()) for name in names]
    additional = query['additional_consumers']
    require(len(additional) == 2 and len({row['binary'] for row in additional}) == 2,
            'Keep both declared additional query-input consumers')
    profiles = []
    for prior in value['profiles']:
        module = prior['preset'] == 'modules_native'
        tests = sorted(set(prior['tests']) | {('module_' if module else '') + row['test'] for row in additional})
        targets = set(prior['targets']) | {row['binary'].replace('teaql_', 'teaql_module_', 1)
            if module else row['binary'] for row in additional}
        if not module:
            targets.update(profile['native_roles'].values())
        inventory_path = BASE / ('historical_entity_runtime_original/modules_native/complete_inventory.json.gz'
            if module else 'historical_query_original_native/native/complete_inventory.json.gz')
        document = strict_json(gzip.decompress(inventory_path.read_bytes()).decode())
        profiles.append({'preset': prior['preset'], 'targets': sorted(targets), 'tests': tests,
            'fixture_closure': fixture_closure(document, tests),
            'inventory_path': str(inventory_path.relative_to(ROOT)), 'inventory_sha256': digest(inventory_path)})
    by_name = {row['preset']: row for row in profiles}
    require([(len(by_name[name]['targets']), len(by_name[name]['tests']), len(by_name[name]['fixture_closure']))
             for name in ['native', 'modules_native']] == [(245, 349, 384), (203, 263, 296)],
            'The complete original dependency and fixture closures differ')
    return {'schema': 'teaql.cpp.historical_query_complete_family.v1', 'parent_family_sha256': PARENT_SHA256,
        'original_registries_sha256': original, 'additional_consumers': additional,
        'native_profile_roles': profile['native_roles'], 'profiles': profiles,
        'scope': 'Complete original observer, declared adapter and helper build dependency inventory; execution still requires separate evidence',
        'initial_original_run_relabelled': False, 'current_runtime_acceptance': False,
        'whole_stage_complete': False, 'whole_goal_complete': False}


def validate(value):
    require(same(value, canonical()), 'Do not omit original adapter consumers or helper dependencies')
    return value


def controls():
    value = canonical()
    spec = importlib.util.spec_from_file_location('imported_complete_query_family', Path(__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    variants = []
    for index in range(2):
        for key in ['targets', 'tests', 'fixture_closure']:
            changed = copy.deepcopy(value)
            changed['profiles'][index][key].pop()
            variants.append(changed)
    for key in ['additional_consumers', 'native_profile_roles', 'original_registries_sha256']:
        changed = copy.deepcopy(value)
        changed[key] = [] if key == 'additional_consumers' else {}
        variants.append(changed)
    for key in ['initial_original_run_relabelled', 'current_runtime_acceptance', 'whole_stage_complete', 'whole_goal_complete']:
        changed = copy.deepcopy(value)
        changed[key] = True
        variants.append(changed)
    changed = copy.deepcopy(value)
    changed['parent_family_sha256'] = '0' * 64
    variants.append(changed)
    rejected = 0
    for module in [sys.modules[__name__], imported]:
        module.validate(value)
        for changed in variants:
            try:
                module.validate(changed)
            except ValueError:
                rejected += 1
            else:
                raise ValueError('An incomplete or relabelled original family was admitted')
    return {'optimized': bool(sys.flags.optimize), 'direct_and_imported': True,
            'corruptions_rejected': rejected, 'runtime_executed': False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--controls', action='store_true')
    args = parser.parse_args()
    print(json.dumps(controls() if args.controls else canonical(), indent=2))


if __name__ == '__main__':
    main()
