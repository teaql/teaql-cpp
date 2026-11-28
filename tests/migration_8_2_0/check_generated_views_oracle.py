"""Reject altered original subtype decisions in direct/imported ordinary/optimized use."""
import copy
import importlib.util
import json
from pathlib import Path
import sys

import generated_views_oracle as contract
from check_generated_query_oracle import controls, require
from run_generator_compiler import BASE, ROOT

ORACLE = BASE / 'm6_generated_views_original_public_worker.json'
SOURCE = ROOT / 'tests/parity/generated_views_8_2_0_original.rs'


def extra_controls(module):
    original = json.loads(ORACLE.read_bytes())
    source = SOURCE.read_bytes()
    rejected = 0
    cases = ['coerced_ok', 'deep_subtype', 'ancestor', 'typed_null', 'wrong_owner',
             'wrong_error', 'late_error', 'lost_identity', 'lost_clone', 'shared_identity',
             'type_property', 'type_presence', 'mutation_owner', 'lost_json', 'invented_json',
             'wrong_static_type', 'extra_field', 'coerced_row', 'nontext_id', 'empty_corpus']
    for case in cases:
        invalid = copy.deepcopy(original)
        values = invalid['maintainer_probe']['observation']
        missing = next(row for row in values if row['id'] == 'school/missing')
        success = next(row for row in values if row['id'] == 'school/Academy')
        failure = next(row for row in values if row['id'] == 'school/ResearchAcademy')
        if case == 'coerced_ok':
            success['ok'] = 1
        elif case in ['deep_subtype', 'ancestor', 'typed_null']:
            name = {'deep_subtype': 'school/ResearchAcademy', 'ancestor': 'academy/School',
                    'typed_null': 'school/typed_null'}[case]
            next(row for row in values if row['id'] == name)['ok'] = True
        elif case == 'wrong_owner':
            failure['entity'] = 'Academy'
        elif case in ['wrong_error', 'late_error']:
            name = 'school/invalid_hint_bad_scalar' if case == 'late_error' else failure['id']
            next(row for row in values if row['id'] == name)['message'] = 'native scalar error'
        elif case in ['lost_identity', 'lost_clone', 'shared_identity']:
            key = {'lost_identity': 'runtime_type', 'lost_clone': 'clone_runtime_type',
                   'shared_identity': 'shared_graph_runtime_type'}[case]
            success[key] = 'School'
        elif case in ['type_property', 'type_presence', 'mutation_owner']:
            key = {'type_property': 'type_property', 'type_presence': 'type_present',
                   'mutation_owner': 'mutation_has_type'}[case]
            success[key] = True
        elif case == 'lost_json':
            success['json_type'] = None
        elif case == 'invented_json':
            missing['json_type'] = 'School'
        elif case == 'wrong_static_type':
            success['static_type'] = 'Academy'
        elif case == 'extra_field':
            success['normalized'] = True
        elif case == 'coerced_row':
            values[0] = list(missing.values())
        elif case == 'nontext_id':
            values[0]['id'] = False
        elif case == 'empty_corpus':
            values.clear()
        try:
            module.observations(invalid, copy.deepcopy(invalid), source)
        except (ValueError, RuntimeError):
            rejected += 1
        else:
            raise ValueError('A subtype admission/carrier corruption was accepted: ' + case)
    return rejected


def main():
    require(not sys.argv[1:], 'No filtering of generated readonly view controls is allowed')
    spec = importlib.util.spec_from_file_location('imported_generated_views_oracle',
                                                 Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    for module in [contract, imported]:
        rejected = controls(module, oracle_path=ORACLE, reference_path=ORACLE,
            source_path=SOURCE, count=64, value_field='runtime_type', duplicate_id='school/missing')
        require(len(rejected) == 21 and extra_controls(module) == 20,
                'Require every shared and independent subtype corruption')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        public_cases=64, shared_corruptions_per_module=21, subtype_corruptions_per_module=20)))


if __name__ == '__main__':
    main()
