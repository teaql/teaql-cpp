"""Check complete roll-up admission and exact language spelling adaptations under -O."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
from types import SimpleNamespace

import generated_rollup_oracle as contract
from check_generated_query_oracle import controls, require
from run_generator_compiler import BASE, ROOT


def native_controls(module, values, methods):
    original = copy.deepcopy(values)
    adapted = module.native_observations(values, methods)
    require(values == original, 'Native adaptation must not rewrite retained original evidence')
    for before, after in zip(values, adapted):
        expected = before['value']
        for rust in methods[before['id']]:
            expected = expected.replace('method: Some("' + rust + '")',
                'method: Some("' + module.NATIVE_METHODS[rust] + '")')
        require(after == dict(before, value=expected),
                'Only declared native method tokens may differ in a complete record')
    selected = next(index for index, row in enumerate(values) if methods[row['id']])
    rust = methods[values[selected]['id']][0]
    token = 'method: Some("' + rust + '")'
    rejected = 0
    for case in ['missing_method', 'duplicate_method', 'wrong_method', 'already_native',
                 'unknown_method', 'unexpected_native', 'missing_case', 'reordered',
                 'duplicate_case', 'nontext', 'coerced_row', 'nonlist']:
        invalid = copy.deepcopy(values)
        if case == 'missing_method':
            invalid[selected]['value'] = invalid[selected]['value'].replace(token, 'method: None')
        elif case == 'duplicate_method':
            invalid[selected]['value'] += token
        elif case == 'wrong_method':
            invalid[selected]['value'] = invalid[selected]['value'].replace(token,
                'method: Some("roll_up_to_another_model")')
        elif case == 'already_native':
            invalid[selected]['value'] = invalid[selected]['value'].replace(token,
                'method: Some("' + module.NATIVE_METHODS[rust] + '")')
        elif case == 'unknown_method':
            invalid[selected]['value'] += 'method: Some("roll_up_to_another_model")'
        elif case == 'unexpected_native':
            invalid[selected]['value'] += 'method: Some("rollUpToPlatform")'
        elif case == 'missing_case':
            invalid.pop()
        elif case == 'reordered':
            invalid.reverse()
        elif case == 'duplicate_case':
            invalid[1]['id'] = invalid[0]['id']
        elif case == 'nontext':
            invalid[selected]['value'] = 7
        elif case == 'coerced_row':
            invalid[selected] = list(invalid[selected].values())
        elif case == 'nonlist':
            invalid = tuple(invalid)
        try:
            module.native_observations(invalid, methods)
        except (ValueError, RuntimeError):
            rejected += 1
        else:
            raise ValueError('An undeclared spelling adaptation was admitted: ' + case)
    return rejected


def main():
    require(not sys.argv[1:], 'No filtering of generated roll-up oracle admission is allowed')
    spec = importlib.util.spec_from_file_location('imported_generated_rollup_oracle',
                                                 Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    for module in [contract, imported]:
        for entry, filename, source, count, methods in [
            (module.publication, 'm6_publication_original_checked_worker.json',
             'query_publication_8_2_0_original.rs', 10, module.PUBLICATION_METHODS),
            (module.execution, 'm6_publication_execution_original_initial_worker.json',
             'query_publication_execution_8_2_0_original.rs', 12, module.EXECUTION_METHODS),
        ]:
            oracle_path = BASE / filename
            source_path = ROOT / 'tests/parity' / source
            rejected = controls(SimpleNamespace(observations=entry), oracle_path=oracle_path,
                reference_path=oracle_path, source_path=source_path, count=count,
                value_field='value', duplicate_id=next(iter(methods)))
            require(len(rejected) == 21, 'Require every shared oracle corruption')
            oracle = json.loads(oracle_path.read_bytes())
            require(native_controls(module, oracle['maintainer_probe']['observation'], methods) == 12,
                    'Require every independent native method corruption')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        families=2, shared_corruptions_per_family_and_module=21,
        native_corruptions_per_family_and_module=12)))


if __name__ == '__main__':
    main()
