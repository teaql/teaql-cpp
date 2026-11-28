"""Reject incomplete SQLite timing observations under both import forms."""
import copy
import importlib.util
import json
from pathlib import Path
import sys

import query_live_resolution_oracle as contract
from check_generated_query_oracle import controls, require
from run_generator_compiler import BASE, ROOT

ORACLE = BASE / 'm6_live_resolution_original_schema_worker.json'
SOURCE = ROOT / 'tests/parity/query_live_resolution_8_2_0_original.rs'


def additional(module):
    oracle = json.loads(ORACLE.read_bytes())
    source = SOURCE.read_bytes()
    rejected = 0
    for case in ['sql_type', 'empty_sql', 'sql_item_type', 'early_execution', 'coerced_early_count',
                 'count_type', 'coerced_count', 'stale_target', 'missing_case', 'extra_field']:
        invalid = copy.deepcopy(oracle)
        values = invalid['maintainer_probe']['observation']
        if case == 'sql_type':
            values[0]['sql'] = ''
        elif case == 'empty_sql':
            values[0]['sql'] = []
        elif case == 'sql_item_type':
            values[0]['sql'][0] = None
        elif case == 'early_execution':
            values[0]['before_poll_statements'] = 1
        elif case == 'coerced_early_count':
            values[0]['before_poll_statements'] = False
        elif case == 'count_type':
            values[0]['counts'] = '2'
        elif case == 'coerced_count':
            values[0]['counts'] = [True]
        elif case == 'stale_target':
            values[1]['counts'] = [2]
        elif case == 'missing_case':
            values.pop()
        elif case == 'extra_field':
            values[0]['normalized'] = True
        try:
            module.observations(invalid, copy.deepcopy(invalid), source)
        except (ValueError, RuntimeError):
            rejected += 1
        else:
            raise ValueError('Corrupt SQLite timing evidence was admitted: ' + case)
    return rejected


def main():
    require(not sys.argv[1:], 'No filtering of SQLite timing controls is allowed')
    spec = importlib.util.spec_from_file_location('imported_live_resolution', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    for module in [contract, imported]:
        require(len(controls(module, oracle_path=ORACLE, reference_path=ORACLE, source_path=SOURCE,
                             count=2, value_field='sql', duplicate_id='unchanged_target')) == 21
                and additional(module) == 10, 'Require every shared and timing corruption')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
                         shared_corruptions_per_module=21, timing_corruptions_per_module=10)))


if __name__ == '__main__':
    main()
