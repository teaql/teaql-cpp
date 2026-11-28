"""Retain whole original E terminal observations with exact native call spellings."""
import copy
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import BASE, load_worker

ORIGINAL = BASE / 'm6_expression_runtime_original_typed_worker.json'
ORIGINAL_SHA256 = '37b29e2613754883ab1671c8b6e72cd7980c0fd96ab1430e88b49a4562351eb2'
CASES = ['scalar/value', 'scalar/null', 'scalar/missing', 'root/loaded/rank',
         'root/missing/rank', 'entity/value', 'entity/null', 'entity/missing',
         *[case for state in ['value', 'empty', 'null', 'missing']
           for case in ['list/' + state, *['list/' + state + '/' + child
                        for child in ['first/rank', 'get1/rank', 'get9/rank']]]]]
NATIVE_CALLS = {'get_rank()': 'getRank()', 'try_eval()': 'tryEval()',
    'or_if_null(<fallback>)': 'orIfNull(<fallback>)',
    'or_else_if_null(<fallback>)': 'orElseIfNull(<fallback>)',
    'or_default_if_null()': 'orDefaultIfNull()'}


def canonical(value):
    return json.dumps(value, sort_keys=True, ensure_ascii=False, allow_nan=False)


def original_worker():
    job = load_worker()
    data = ORIGINAL.read_bytes()
    job.require(job.sha(data) == ORIGINAL_SHA256, 'Preserve the complete original terminal compiler receipt')
    return job.strict_json(data)


def raw_observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require exact compiler documents and observer bytes without coercion')
    probe = validate_binding(oracle, reference, source)
    job.require(canonical(oracle) == canonical(original_worker()),
                'The complete original compiler result cannot be replaced or normalized')
    for key in ['model_sha256', 'references_before', 'configuration', 'native_metadata']:
        job.require(canonical(oracle[key]) == canonical(reference[key]),
                    'Keep reference bindings and JSON scalar types exact: ' + key)
    values = probe['observation']
    job.require(type(values) is list and len(values) == len(CASES)
        and [row.get('id') for row in values] == CASES
        and '9001' not in canonical(values),
        'Require every ordered scalar/entity/list result and diagnostic privacy')
    return values


def native_observations(values):
    job = load_worker()
    job.require(canonical(values) == canonical(original_worker()['maintainer_probe']['observation']),
                'Only the complete unchanged original E matrix may receive native spelling metadata')
    result = copy.deepcopy(values)

    def native(text):
        job.require(type(text) is str, 'Native expression metadata must remain text')
        for rust, cpp in NATIVE_CALLS.items():
            job.require(cpp not in text, 'Do not adapt an already-native original expression')
            text = text.replace(rust, cpp)
        return text

    def failure(value):
        if not value['ok']:
            value['human'] = native(value['human'])
            for key in ['originalExpression', 'expressionWithBrokenPoint']:
                if value['wire'][key] is not None:
                    value['wire'][key] = native(value['wire'][key])

    def thrown(value):
        if value['error'] is not None:
            value['error'] = native(value['error'])

    for row in result:
        failure(row['try'])
        if 'size' in row:
            failure(row['size'])
        if 'terminals' in row:
            for terminal in row['terminals']:
                terminal['call'] = native(terminal['call'])
                thrown(terminal['outcome'])
        else:
            thrown(row['eval'])
            thrown(row['unwrap'])
    return result


def observations(oracle, reference, source):
    return native_observations(raw_observations(oracle, reference, source))
