"""Exercise sealed execution-phase admission directly and through an imported helper."""
import copy
import importlib.util
import json
from pathlib import Path
import sys

import query_publication_execution_oracle as contract
from check_generated_query_oracle import controls, require
from run_generator_compiler import BASE, ROOT

ORACLE = BASE / 'm6_publication_execution_original_initial_worker.json'
SOURCE = ROOT / 'tests/parity/query_publication_execution_8_2_0_original.rs'


def extra_controls(module):
    oracle = json.loads(ORACLE.read_bytes())
    source = SOURCE.read_bytes()
    rejected = 0
    for case in ['missing', 'reordered', 'duplicate', 'unknown_field', 'empty_value',
                 'nontext_value', 'nontext_outcome', 'wrong_phase', 'missing_panic', 'coerced_record']:
        invalid = copy.deepcopy(oracle)
        values = invalid['maintainer_probe']['observation']
        if case == 'missing':
            values.pop()
        elif case == 'reordered':
            values.reverse()
        elif case == 'duplicate':
            values[1]['id'] = values[0]['id']
        elif case == 'unknown_field':
            values[0]['normalized'] = True
        elif case == 'empty_value':
            values[0]['value'] = ''
        elif case == 'nontext_value':
            values[0]['value'] = {}
        elif case == 'nontext_outcome':
            values[0]['outcome'] = False
        elif case == 'wrong_phase':
            values[1]['outcome'] = 'ok'
        elif case == 'missing_panic':
            values[-1]['outcome'] = 'error'
        elif case == 'coerced_record':
            values[0] = list(values[0].values())
        reference = copy.deepcopy(invalid)
        try:
            module.observations(invalid, reference, source)
        except (ValueError, RuntimeError):
            rejected += 1
        else:
            raise ValueError('Execution phase corruption was admitted: ' + case)
    return rejected


def main():
    require(not sys.argv[1:], 'No filtering of execution-phase admission controls is allowed')
    spec = importlib.util.spec_from_file_location('imported_execution_oracle', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    for module in [contract, imported]:
        rejected = controls(module, oracle_path=ORACLE, reference_path=ORACLE, source_path=SOURCE,
                            count=12, value_field='value', duplicate_id='purpose_staged')
        require(len(rejected) == 21 and extra_controls(module) == 10,
                'Require all shared and independent shape/phase corruptions')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
                         shared_corruptions_per_module=21, phase_corruptions_per_module=10)))


if __name__ == '__main__':
    main()
