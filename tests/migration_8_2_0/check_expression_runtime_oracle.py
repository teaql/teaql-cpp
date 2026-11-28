"""Reject incomplete E matrices and undocumented native spelling changes under -O."""
import copy
import importlib.util
import json
from pathlib import Path
import sys

import expression_runtime_oracle as contract
from check_generated_query_oracle import controls, require
from run_generator_compiler import ROOT

SOURCE = ROOT / 'tests/parity/expression_runtime_8_2_0_original.rs'


def extra_controls(module):
    original = module.original_worker()
    source = SOURCE.read_bytes()
    raw = original['maintainer_probe']['observation']
    adapted = module.native_observations(raw)
    require(raw == original['maintainer_probe']['observation'] and len(adapted) == 24,
            'Keep complete original observations unchanged')
    # Only diagnostics/calls change spelling; returned values and canonical wire
    # identity, failure/attempted locations and preload guidance remain exact.
    for before, after in zip(raw, adapted):
        for field in ['try', 'size']:
            if field in before:
                for key in ['ok', 'value']:
                    require(before[field][key] == after[field][key], 'Do not normalize values or success')
                if not before[field]['ok']:
                    for key in ['code', 'location', 'instancePath', 'breakPoint', 'attemptedLocation',
                                'attemptedInstancePath', 'breakPointIndex', 'suggestedFix']:
                        require(before[field]['wire'][key] == after[field]['wire'][key],
                                'Native method names cannot change canonical diagnostic identity')
    rejected = 0
    for case in ['bool_ok', 'bool_index', 'lost_value', 'changed_null', 'wrong_failure', 'wrong_attempt',
                 'lost_broken', 'double_broken', 'entity_id', 'wrong_terminal', 'fallback_called',
                 'lost_null_message', 'extra_record', 'empty', 'already_native', 'unknown_method',
                 'changed_human', 'lost_field', 'native_value', 'coerced_source']:
        invalid = copy.deepcopy(original)
        values = invalid['maintainer_probe']['observation']
        row = next(v for v in values if v['id'] == 'root/missing/rank')
        if case == 'bool_ok': row['try']['ok'] = 0
        elif case == 'bool_index': row['try']['wire']['breakPointIndex'] = False
        elif case == 'lost_value': values[0]['try']['value'] = None
        elif case == 'changed_null': values[1]['try']['value'] = 0
        elif case == 'wrong_failure': row['try']['wire']['location'] = []
        elif case == 'wrong_attempt': row['try']['wire']['attemptedLocation'] = []
        elif case == 'lost_broken': row['try']['wire']['expressionWithBrokenPoint'] = row['try']['wire']['originalExpression']
        elif case == 'double_broken': row['try']['wire']['expressionWithBrokenPoint'] += '<broken>'
        elif case == 'entity_id': row['try']['wire']['entityId'] = 9001
        elif case == 'wrong_terminal': row['terminals'][0]['call'] = 'unwrap()'
        elif case == 'fallback_called': row['terminals'][3]['callbacks'] = 1
        elif case == 'lost_null_message': values[1]['terminals'][1]['outcome']['error'] = None
        elif case == 'extra_record': values.append(copy.deepcopy(values[-1]))
        elif case == 'empty': values.clear()
        elif case == 'already_native': row['try']['wire']['originalExpression'] = row['try']['wire']['originalExpression'].replace('get_rank()', 'getRank()')
        elif case == 'unknown_method': row['try']['wire']['originalExpression'] = row['try']['wire']['originalExpression'].replace('get_rank()', 'guess_rank()')
        elif case == 'changed_human': row['try']['human'] += ' normalized'
        elif case == 'lost_field': del row['try']['wire']['suggestedFix']
        elif case == 'native_value': values[0]['try']['value'] = 'getRank()'
        try:
            module.observations(invalid, copy.deepcopy(invalid), bytearray(source) if case == 'coerced_source' else source)
        except (ValueError, RuntimeError):
            rejected += 1
        else:
            raise ValueError('An E terminal or native spelling corruption was admitted: ' + case)
    return rejected


def main():
    require(not sys.argv[1:], 'No filtering of the runtime E oracle controls is allowed')
    spec = importlib.util.spec_from_file_location('imported_expression_runtime_oracle', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    for module in [contract, imported]:
        rejected = controls(module, oracle_path=module.ORIGINAL, reference_path=module.ORIGINAL,
            source_path=SOURCE, count=24, value_field='try', duplicate_id=module.CASES[0])
        require(len(rejected) == 21 and extra_controls(module) == 20,
                'Require every shared and E-specific corruption control')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        complete_records=24, shared_corruptions_per_module=21, terminal_corruptions_per_module=20)))


if __name__ == '__main__':
    main()
