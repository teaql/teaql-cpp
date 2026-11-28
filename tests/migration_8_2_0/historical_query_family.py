"""Bind every literal-impact corpus to complete original observer families and fixtures."""
import argparse
import functools
import gzip
import hashlib
import json
from pathlib import Path
import subprocess
import historical_entity_runtime as historical
from historical_inmemory import fixture_closure
from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from stream_capture_decision_contract import same

CPP = historical.CPP
IMPACT = BASE / 'query_provenance_historical_impact.json'
OUTPUT = BASE / 'historical_query_family_inventory.json'
ORIGINAL = BASE / 'historical_entity_runtime_original'
PREDECESSORS = {
    'core_aux_debug_cases.json.gz': 'core_aux_debug_5_0_6_cases.json.gz',
    'data_service_model_cases.json.gz': 'data_service_model_5_0_6_cases.json.gz',
    'data_service_model_scope_cases.json.gz': 'data_service_model_scope_baseline_5_0_6_cases.json.gz',
    'purposed_query_debug_cases.json.gz': 'purposed_query_debug_5_0_6_cases.json.gz',
    'query_debug_cases.json.gz': 'query_debug_5_0_6_cases.json.gz',
    'relation_model_cases.json.gz': 'relation_model_5_0_6_cases.json.gz',
    'request_api_cases.json.gz': 'request_api_5_0_6_cases.json.gz',
    'matching_statistics_inputs_5_0_6_cases.json.gz': 'matching_statistics_inputs_complete_5_0_6_cases.json.gz',
    'query_predicate_execution_5_0_6_cases.json.gz': 'query_predicate_typed_execution_5_0_6_cases.json.gz',
}
MANUAL = {
    'business_id_lookups': 'business_id_lookups_5_0_6_cases.json.gz',
    'derived_query_composition': 'derived_query_composition_source_5_0_6_cases.json.gz',
    'derived_query_diagnostics': 'derived_query_diagnostics_5_0_6_cases.json.gz',
    'generated_relation_analysis': 'generated_relation_analysis_5_0_6_cases.json.gz',
    'query_keys': 'query_keys_5_0_6_cases.json.gz',
    'stream_shapes': 'stream_shapes_5_0_6_cases.json.gz',
}


def blob(name):
    return subprocess.check_output(['git', 'show', CPP + ':' + name], cwd=ROOT)


def original_file(name):
    require(hashlib.sha256(blob(name)).hexdigest() == digest(ROOT / name),
            'An original query-family input changed: ' + name)
    return ROOT / name


def properties(row):
    return {item['name']: item['value'] for item in row.get('properties', [])}


def binary_names(row):
    return {Path(arg.split('=', 1)[-1] if arg.startswith('--cpp=') else arg).name
            for arg in row.get('command', [])}


def profile(inventory, seed_tests, targets, module=False, module_contracts=None):
    tests = {row['name']: row for row in inventory['tests']}
    selected_targets = {name.replace('teaql_', 'teaql_module_', 1) if module else name for name in targets}
    present = {target for target in selected_targets if any(target in binary_names(row) for row in tests.values())}
    declared_cases = set()
    if module:
        require(module_contracts is not None, 'Original module declarations are required')
        for row in module_contracts['contracts']:
            target = 'teaql_module_' + row['stem']
            names = ['module_' + case['name'] for case in row['cases']] if 'cases' in row else [
                'module_' + row['stem']]
            if target in selected_targets and names:
                require(set(names) <= set(tests), 'An original declared module case lost its registration')
                present.add(target)
                declared_cases.update(names)
    require(module or present == selected_targets, 'A native family executable has no original consumer')
    selected = {name for name, row in tests.items() if binary_names(row) & present}
    selected.update(declared_cases)
    if not module:
        require(set(seed_tests) <= set(tests), 'An original driver comparison lost its registration')
        selected.update(seed_tests)
    while True:
        closure = fixture_closure(inventory, sorted(selected))
        groups = {group for name in closure for group in properties(tests[name]).get('FIXTURES_SETUP', [])}
        groups.discard('module_source_contract_bindings')
        extra = {name for name, row in tests.items() if
            (name.endswith('_controls') or name.endswith('_cli_source_rust_parity')) and
            groups.intersection(properties(row).get('FIXTURES_REQUIRED', []))}
        if extra <= selected:
            break
        selected.update(extra)
    return {'preset': 'modules_native' if module else 'native', 'targets': sorted(present),
            'tests': sorted(selected), 'fixture_closure': fixture_closure(inventory, sorted(selected)),
            'targets_without_original_frontend_consumer': sorted(selected_targets - present)}


@functools.lru_cache(maxsize=1)
def canonical():
    lock = historical.validate_lock(strict_json(historical.LOCK.read_text()))
    receipt = strict_json((ORIGINAL / 'report.json').read_text())
    historical.validate_report(receipt, lock, ORIGINAL)
    impact = strict_json(IMPACT.read_text())
    require(len(impact['corpora']) == 88, 'Keep the complete literal impact inventory')
    paths = {row['path'] for row in impact['corpora']}
    require(len(paths) == 88, 'Literal impact paths must be unique')
    corpora = {}
    for row in impact['corpora']:
        path = original_file(row['path'])
        require(digest(path) == row['sha256'], 'Literal impact corpus changed')
        value = strict_json(gzip.decompress(path.read_bytes()).decode())
        require(type(value) is dict and type(value.get('cases')) is list and value['cases'],
                'A complete original query corpus is required')
        corpora[row['path']] = value
    families, owners, seed_tests, targets = [], {}, set(), set()
    for path in sorted((ROOT / 'tests/parity').glob('*contracts*5_0_6.json')):
        value = strict_json(path.read_text())
        entries = value.get('contracts', [])
        if type(entries) is not list or not any(type(row) is dict and row.get('corpus') in paths for row in entries):
            continue
        relative = str(path.relative_to(ROOT))
        original_file(relative)
        rows = []
        for entry in entries:
            test = entry.get('native_test', entry.get('test'))
            target = entry.get('native_target', entry.get('binary'))
            require(type(test) is str and type(target) is str, 'A complete registry row needs its native consumer: ' + relative)
            row = {'name': entry['name'], 'test': test, 'target': target,
                   'corpus': entry.get('corpus'), 'count': entry.get('count', entry.get('corpus_count'))}
            rows.append(row)
            seed_tests.add(test)
            targets.add(target)
            if row['corpus'] in paths:
                owners.setdefault(row['corpus'], []).append({'registry': relative, 'test': test, 'target': target})
        families.append({'registry': relative, 'sha256': digest(path), 'contracts': rows})
    for stem, filename in MANUAL.items():
        name = 'tests/parity/' + filename
        require(name in paths, 'A manual original family has no impact input')
        test, target = stem + '_rust_parity', 'teaql_' + stem + '_probe'
        owners.setdefault(name, []).append({'registry': None, 'test': test, 'target': target})
        seed_tests.add(test)
        targets.add(target)
    dispositions = []
    for name, value in corpora.items():
        row = {'path': name, 'sha256': digest(ROOT / name), 'baseline': value.get('baseline'),
               'cases': len(value['cases'])}
        filename = Path(name).name
        if filename in PREDECESSORS:
            accepted = 'tests/parity/' + PREDECESSORS[filename]
            require(accepted in owners, 'A predecessor has no complete accepted observer')
            before = [case['input'] for case in value['cases']]
            after = [case['input'] for case in corpora[accepted]['cases']]
            require(same(before, after), 'A predecessor changed the complete input sequence')
            require(not same(value['cases'], corpora[accepted]['cases']), 'A predecessor was incorrectly classified')
            row.update(role='preserved_predecessor_with_same_inputs_and_distinct_expected_results',
                       accepted_corpus=accepted, complete_input_sequence_unchanged=True,
                       original_expected_results_rewritten=False, observer_owners=owners[accepted])
        elif filename == 'query_keys_32_5_0_6_cases.json.gz':
            row.update(role='preserved_32_bit_preparation_variant',
                       observer_owners=owners['tests/parity/query_keys_5_0_6_cases.json.gz'],
                       native64_execution_is_32_bit_acceptance=False,
                       actual_rust_mips_execution=False)
        else:
            require(name in owners, 'Unmapped original query corpus: ' + name)
            row.update(role='accepted_original_observer_input', observer_owners=owners[name])
        dispositions.append(row)
    inventories = {}
    specifications = []
    module_source = blob('modules/contracts.json')
    module_contracts = strict_json(module_source.decode())
    for preset in ['native', 'modules_native']:
        path = ORIGINAL / preset / 'complete_inventory.json.gz'
        inventory = strict_json(gzip.decompress(path.read_bytes()).decode())
        inventories[preset] = {'path': str(path.relative_to(ROOT)), 'sha256': digest(path),
                               'registrations': len(inventory['tests'])}
        specifications.append(profile(inventory, seed_tests, targets, preset == 'modules_native', module_contracts))
    return {'schema': 'teaql.cpp.historical_query_family_inventory.v1', 'cpp_commit': CPP,
            'runtime_commit': historical.RUST, 'generator_commit': historical.GENERATOR,
            'impact_sha256': digest(IMPACT), 'original_inventory_receipt_sha256': digest(ORIGINAL / 'report.json'),
            'original_inventories': inventories, 'complete_registry_families': families,
            'original_module_contracts_sha256': hashlib.sha256(module_source).hexdigest(),
            'corpora': dispositions, 'profiles': specifications,
            'scope': 'Complete original observer-family and registration inventory; new execution and active routing remain required',
            'whole_stage_complete': False, 'whole_goal_complete': False}


def validate(value):
    require(same(value, canonical()), 'The complete original query-family inventory differs')
    return value


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--write', action='store_true')
    args = parser.parse_args()
    value = canonical()
    if args.write:
        require(not OUTPUT.exists(), 'Completed family inventories are immutable')
        OUTPUT.write_text(json.dumps(value, indent=2) + '\n')
    else:
        validate(strict_json(OUTPUT.read_text()))
    print(json.dumps({'corpora': len(value['corpora']), 'complete_registry_families': len(value['complete_registry_families']),
        'profiles': [{key: len(row[key]) for key in ['targets', 'tests', 'fixture_closure',
                     'targets_without_original_frontend_consumer']} | {'preset': row['preset']} for row in value['profiles']]}))


if __name__ == '__main__':
    main()
