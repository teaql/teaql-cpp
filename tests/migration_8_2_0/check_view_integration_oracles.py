"""Check complete SQLite and Core preparation observation admission in both Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys

import generated_views_sqlite_oracle as sqlite_contract
import list_preparation_oracle as list_contract
from check_generated_query_oracle import controls, require
from run_generator_compiler import BASE, ROOT


def extra_controls(module, oracle, source, family):
    rejected = 0
    cases = (['missing_statement', 'extra_statement', 'nontext_statement', 'dropped_refusal',
              'wrong_error', 'missing_row', 'wrong_id_type', 'lost_identity', 'mutable_hint',
              'wrong_presence', 'invented_name', 'invented_json', 'wrong_static_type', 'extra_field']
             if family == 'sqlite' else
             ['empty_before', 'nontext_before', 'source_changed', 'coerced_unchanged',
              'invented_error', 'lost_value', 'nontext_value', 'accepted_outer_excess', 'wrong_error'])
    for case in cases:
        invalid = copy.deepcopy(oracle)
        values = invalid['maintainer_probe']['observation']
        row = values[0]
        if family == 'sqlite':
            entity = row['rows'][0]
            if case == 'missing_statement':
                row['sql'].pop()
            elif case == 'extra_statement':
                row['sql'].append(row['sql'][0])
            elif case == 'nontext_statement':
                row['sql'][0] = False
            elif case == 'dropped_refusal':
                values[3]['rows'], values[3]['error'] = [], None
            elif case == 'wrong_error':
                values[4]['error'] = 'Graph("Other error")'
            elif case == 'missing_row':
                row['rows'].pop()
            elif case == 'wrong_id_type':
                entity['id'] = True
            elif case == 'lost_identity':
                row['rows'][1]['runtime_type'] = 'School'
            elif case == 'mutable_hint':
                entity['mutation_has_type'] = True
            elif case == 'wrong_presence':
                entity['name_present'] = 1
            elif case == 'invented_name':
                values[2]['rows'][0]['name'] = 'base'
            elif case == 'invented_json':
                values[-1]['rows'][0]['json_type'] = 'ResearchAcademy'
            elif case == 'wrong_static_type':
                entity['static_type'] = 'Academy'
            elif case == 'extra_field':
                entity['normalized'] = True
        else:
            failure = next(value for value in values if value['error'] is not None)
            if case == 'empty_before':
                row['before'] = ''
            elif case == 'nontext_before':
                row['before'] = []
            elif case == 'source_changed':
                row['source_unchanged'] = False
            elif case == 'coerced_unchanged':
                row['source_unchanged'] = 1
            elif case == 'invented_error':
                row['error'] = 'A nested result exceeded a limit'
            elif case == 'lost_value':
                row['value'] = None
            elif case == 'nontext_value':
                row['value'] = []
            elif case == 'accepted_outer_excess':
                failure['error'], failure['value'] = None, row['value']
            elif case == 'wrong_error':
                failure['error'] = 'QUERY_HARD_LIMIT_EXCEEDED'
        try:
            module.observations(invalid, copy.deepcopy(invalid), source)
        except (ValueError, RuntimeError):
            rejected += 1
        else:
            raise ValueError('An invalid complete integration observation was accepted: ' + case)
    return rejected


def main():
    require(not sys.argv[1:], 'No filtering of complete view integration oracle controls is allowed')
    for family, contract, filename, source_name, count, field, extra in [
        ('sqlite', sqlite_contract, 'm6_generated_views_sqlite_outcomes_original_worker.json',
         'generated_views_sqlite_8_2_0_original.rs', 8, 'id', 14),
        ('list', list_contract, 'm6_list_preparation_original_worker.json',
         'list_preparation_8_2_0_original.rs', 24, 'value', 9),
    ]:
        spec = importlib.util.spec_from_file_location('imported_view_integration_' + family,
                                                     Path(contract.__file__))
        imported = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(imported)
        oracle_path = BASE / filename
        source_path = ROOT / 'tests/parity' / source_name
        oracle, source = json.loads(oracle_path.read_bytes()), source_path.read_bytes()
        for module in [contract, imported]:
            rejected = controls(module, oracle_path=oracle_path, reference_path=oracle_path,
                source_path=source_path, count=count, value_field=field,
                duplicate_id=contract.CASES[0])
            require(len(rejected) == 21 and extra_controls(module, oracle, source, family) == extra,
                    'Require every shared and integration-specific corruption')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        shared_corruptions_per_family_and_module=21,
        sqlite_corruptions_per_module=14, list_corruptions_per_module=9)))


if __name__ == '__main__':
    main()
