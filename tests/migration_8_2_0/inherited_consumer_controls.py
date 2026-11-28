"""Check the four explicit inherited fixture inputs and exact driver transition."""
import copy
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from types import SimpleNamespace

import run_current_generated_consumer as consumer
from run_generator_compiler import ROOT, BASE
from service_source_package_binding import require


def validate_transition(value, actual):
    path = BASE / 'm6_inherited_consumers_driver_predecessor.json'
    require(hashlib.sha256(path.read_bytes()).hexdigest()
        == '12ac076ebd52584eab9e7d9ae29eda0ba7cda235f378f69b9b3b20b81b19831d',
        'Preserve the exact previously qualified consumer driver')
    prior = json.loads(path.read_text())
    before = "'TEAQL_REQUEST_SCHEMA', 'TEAQL_REQUEST_ROWS', 'TEAQL_GENERATED_BUSINESS_ID_CASES'}"
    after = """'TEAQL_REQUEST_SCHEMA', 'TEAQL_REQUEST_ROWS', 'TEAQL_GENERATED_BUSINESS_ID_CASES',
               'TEAQL_GENERATED_INHERITED_GRAPH_CASES', 'TEAQL_GENERATED_INHERITED_CHECKER_CASES',
               'TEAQL_GENERATED_INHERITED_PROJECTION_CASES', 'TEAQL_GENERATED_INHERITED_SCOPED_PROJECTION_CASES'}"""
    require(type(value) is dict and value['schema'] == 'teaql.cpp.inherited_consumer_driver_transition.v1'
        and value['whole_goal_complete'] is False
        and value['replacement_before'] == before and value['replacement_after'] == after
        and hashlib.sha256(prior['source'].encode()).hexdigest() == prior['sha256'] == value['before_sha256']
        and prior['source'].count(value['replacement_before']) == 1
        and prior['source'].replace(value['replacement_before'], value['replacement_after'], 1)
            == value['after_source'] == actual
        and hashlib.sha256(actual.encode()).hexdigest() == value['after_sha256'],
        'Only the four recorded inherited input names may change')


def main():
    spec = json.loads((ROOT / 'tests/migration_8_2_0/inherited_consumer_workflows.json').read_text())
    transition = json.loads((BASE / 'm6_inherited_consumers_driver_transition.json').read_text())
    source = (ROOT / 'tests/migration_8_2_0/run_current_generated_consumer.py').read_text()
    validate_transition(transition, source)
    refused, admitted, cli_valid, cli_invalid = 0, 1, 0, 0

    def rejected(action):
        nonlocal refused
        try:
            action()
        except (ValueError, KeyError, TypeError, OSError):
            refused += 1
        except RuntimeError as error:
            if getattr(error, 'code', None) != 'BINDING_MISMATCH':
                raise
            refused += 1
        else:
            raise ValueError('An invalid inherited consumer input was admitted')

    for key, value in [('whole_goal_complete', True), ('after_source', source + '\n'),
                       ('after_sha256', '0' * 64)]:
        bad = copy.deepcopy(transition)
        bad[key] = value
        rejected(lambda bad=bad: validate_transition(bad, source))
    rows = [row for row in spec['workflows'] if 'input_name' in row]
    require(len(rows) == 4 and len({row['input_name'] for row in rows}) == 4,
            'Keep all four explicit inherited input bindings')
    with tempfile.TemporaryDirectory(prefix='teaql_inherited_consumer_controls_') as temporary:
        owned = Path(temporary)
        for row in rows:
            model = spec['models'][row['model_family']]
            args = SimpleNamespace(generation=BASE / model['generation'], generated=BASE / model['generated'],
                baseline=BASE / f"m6_inherited_consumers_{row['name']}_native.json",
                namespace=model['namespace'], mode='modules', receipt=owned / 'unused.json',
                input=[row['input_name'] + '=' + str(ROOT / row['corpus'])], validate_only=True)
            require(consumer.inputs(args)[-1] == {row['input_name']: str(ROOT / row['corpus'])},
                    'The exact new fixture must be bound to its complete native receipt')
            admitted += 1
            invalids = []
            duplicate = copy.copy(args)
            duplicate.input = args.input * 2
            invalids.append(duplicate)
            unbound = copy.copy(args)
            unbound.input = [row['input_name'] + '=' + str(ROOT / 'README.md')]
            invalids.append(unbound)
            crossed = copy.copy(args)
            other = next(value for value in rows if value['name'] != row['name'])
            crossed.input = [row['input_name'] + '=' + str(ROOT / other['corpus'])]
            invalids.append(crossed)
            existing = copy.copy(args)
            existing.receipt = owned / 'existing.json'
            existing.receipt.write_text('Preserve existing evidence\n')
            invalids.append(existing)
            for invalid in invalids:
                rejected(lambda invalid=invalid: consumer.inputs(invalid))
            command = [sys.executable, '-B', *(['-O'] if sys.flags.optimize else []),
                str(ROOT / 'tests/migration_8_2_0/run_current_generated_consumer.py')]

            def argv(current):
                result = list(command)
                for name in ['generation', 'generated', 'baseline', 'receipt', 'namespace', 'mode']:
                    result.extend(['--' + name, str(getattr(current, name))])
                for value in current.input:
                    result.extend(['--input', value])
                return result + ['--validate-only']

            valid = subprocess.run(argv(args), cwd=ROOT, text=True, capture_output=True)
            require(valid.returncode == 0 and 'no compilation or execution claimed' in valid.stdout,
                    'The actual CLI must admit each complete native fixture binding')
            cli_valid += 1
            for invalid in invalids:
                executed = subprocess.run(argv(invalid), cwd=ROOT, text=True, capture_output=True)
                require(executed.returncode != 0, 'The invalid CLI must reject before compilation')
                cli_invalid += 1
            require(existing.receipt.read_text() == 'Preserve existing evidence\n',
                    'Validation cannot overwrite a preceding receipt')
    require(not owned.exists(), 'Remove every task-owned control copy')
    print(json.dumps({'complete': True, 'optimized': bool(sys.flags.optimize),
        'imported_admissions': admitted, 'imported_refusals': refused,
        'cli_admissions': cli_valid, 'cli_refusals': cli_invalid,
        'owned_directory_removed': True, 'whole_goal_complete': False}))


if __name__ == '__main__':
    main()
