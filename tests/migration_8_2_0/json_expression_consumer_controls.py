"""Qualify the single explicit batch-fixture input and preserved driver body."""
import copy
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from types import SimpleNamespace

import run_current_generated_consumer as consumer
from inherited_consumer_controls import validate_transition as validate_inherited_transition
from run_generator_compiler import ROOT, BASE
from service_source_package_binding import require


def validate_transition(value, actual):
    path = BASE / 'm6_json_e_consumers_driver_predecessor.json'
    require(hashlib.sha256(path.read_bytes()).hexdigest()
        == '283d7b5a57665111d1b71bf8e516bd232cfdf49ce9c439bdd7767118fa297996',
        'Keep the complete previously qualified consumer source')
    prior = json.loads(path.read_text())
    before = "'TEAQL_GENERATED_INHERITED_PROJECTION_CASES', 'TEAQL_GENERATED_INHERITED_SCOPED_PROJECTION_CASES'}"
    after = """'TEAQL_GENERATED_INHERITED_PROJECTION_CASES', 'TEAQL_GENERATED_INHERITED_SCOPED_PROJECTION_CASES',
               'TEAQL_GENERATED_JSON_BATCH_CASES'}"""
    require(value['schema'] == 'teaql.cpp.json_expression_consumer_driver_transition.v1'
        and value['whole_goal_complete'] is False
        and prior['source'] == value['before_source']
        and hashlib.sha256(prior['source'].encode()).hexdigest() == prior['sha256'] == value['before_sha256']
        and value['replacement_before'] == before and value['replacement_after'] == after
        and prior['source'].count(before) == 1 and prior['source'].replace(before, after, 1)
            == value['after_source'] == actual
        and hashlib.sha256(actual.encode()).hexdigest() == value['after_sha256'],
        'Only the explicit JSON-batch fixture name may change')
    inherited = json.loads((BASE / 'm6_inherited_consumers_driver_transition.json').read_text())
    validate_inherited_transition(inherited, prior['source'])


def main():
    transition = json.loads((BASE / 'm6_json_e_consumers_driver_transition.json').read_text())
    source = (ROOT / 'tests/migration_8_2_0/run_current_generated_consumer.py').read_text()
    validate_transition(transition, source)
    refused = 0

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
            raise ValueError('A damaged batch-fixture binding was admitted')

    for key, replacement in [('whole_goal_complete', True), ('after_source', source + '\n'),
                             ('replacement_after', source), ('after_sha256', '0' * 64)]:
        bad = copy.deepcopy(transition)
        bad[key] = replacement
        rejected(lambda bad=bad: validate_transition(bad, source))
    spec = json.loads((ROOT / 'tests/migration_8_2_0/json_expression_consumer_workflows.json').read_text())
    row = next(value for value in spec['workflows'] if value['name'] == 'json_batch')
    model = spec['models'][row['model_family']]
    with tempfile.TemporaryDirectory(prefix='teaql_json_e_consumer_controls_') as temporary:
        owned = Path(temporary)
        args = SimpleNamespace(generation=BASE / model['generation'], generated=BASE / model['generated'],
            baseline=BASE / 'm6_json_e_consumers_json_batch_native.json', namespace=model['namespace'],
            mode='modules', receipt=owned / 'unused.json',
            input=[row['input_name'] + '=' + str(ROOT / row['corpus'])], validate_only=True)
        require(consumer.inputs(args)[-1] == {row['input_name']: str(ROOT / row['corpus'])},
                'The full batch corpus must be bound by the complete native receipt')
        invalids = []
        for bindings in [args.input * 2, ['UNKNOWN_INPUT=' + str(ROOT / row['corpus'])],
            [row['input_name'] + '=' + str(ROOT / 'README.md')],
            [row['input_name'] + '=' + str(ROOT / 'tests/parity/generated_model_json_corpus_8_2_0.json')]]:
            invalid = copy.copy(args)
            invalid.input = bindings
            invalids.append(invalid)
        existing = copy.copy(args)
        existing.receipt = owned / 'existing.json'
        existing.receipt.write_text('Keep preceding execution evidence\n')
        invalids.append(existing)
        for invalid in invalids:
            rejected(lambda invalid=invalid: consumer.inputs(invalid))

        def command(current):
            result = [sys.executable, '-B', *(['-O'] if sys.flags.optimize else []),
                str(ROOT / 'tests/migration_8_2_0/run_current_generated_consumer.py')]
            for name in ['generation', 'generated', 'baseline', 'receipt', 'namespace', 'mode']:
                result.extend(['--' + name, str(getattr(current, name))])
            for value in current.input:
                result.extend(['--input', value])
            return result + ['--validate-only']

        valid = subprocess.run(command(args), cwd=ROOT, capture_output=True, text=True)
        require(valid.returncode == 0 and 'no compilation or execution claimed' in valid.stdout,
                'The real CLI must admit the complete batch binding without executing')
        for invalid in invalids:
            executed = subprocess.run(command(invalid), cwd=ROOT, capture_output=True, text=True)
            require(executed.returncode != 0, 'The real CLI must reject every invalid binding')
        require(existing.receipt.read_text() == 'Keep preceding execution evidence\n',
                'Validation must preserve existing receipts')
    require(not owned.exists(), 'Remove the task-owned control directory')
    print(json.dumps({'complete': True, 'optimized': bool(sys.flags.optimize),
        'imported_admissions': 2, 'imported_refusals': refused,
        'cli_admissions': 1, 'cli_refusals': len(invalids), 'owned_directory_removed': True,
        'whole_goal_complete': False}))


if __name__ == '__main__':
    main()
