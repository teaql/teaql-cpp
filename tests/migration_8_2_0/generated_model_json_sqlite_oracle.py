"""Complete real SQLite results, strict model JSON and typed E observations."""
import copy
import json

from generated_query_oracle import validate_binding
from generated_expression_sqlite_oracle import NATIVE_CALLS
from run_generator_compiler import BASE, load_worker

ORIGINAL = BASE / 'm6_generated_json_sqlite_original_worker.json'
ORIGINAL_SHA256 = '3c2f7cb301d1efc8116ad2c11ecfc1a92f2aa0490ce835883b3eba7addc4745b'
CASES = ['school/minimal', 'school/enhanced', 'platform/list']


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def raw_observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete compiler records and observer bytes')
    probe = validate_binding(oracle, reference, source)
    data = ORIGINAL.read_bytes()
    job.require(job.sha(data) == ORIGINAL_SHA256 and canonical(oracle) == canonical(job.strict_json(data)),
                'Preserve the complete original SQLite JSON compiler result')
    for key in ['model_sha256', 'references_before', 'configuration', 'native_metadata']:
        job.require(canonical(oracle[key]) == canonical(reference[key]), 'Preserve the exact SQLite JSON model binding')
    values = probe['observation']
    job.require(type(values) is list and [row['id'] for row in values] == CASES
        and all(type(row['readStatements']) is int and row['readStatements'] == 0 for row in values)
        and sum(len(row['sql']) for row in values) == 5,
        'Require three real queries, five statements and zero additional JSON/E database work')
    for row in values:
        encoded = row['json']
        job.require(type(encoded) is dict and set(encoded) == {'ok', 'text', 'value', 'wire', 'human'}
            and encoded['ok'] is True and type(encoded['text']) is str
            and encoded['wire'] is None and encoded['human'] is None
            and canonical(job.strict_json(encoded['text'])) == canonical(encoded['value']),
            'Retain the exact strict JSON serialization and typed value of every loaded graph')
    return values


def observations(oracle, reference, source):
    result = copy.deepcopy(raw_observations(oracle, reference, source))
    for row in result:
        for name in ['rank', 'platform', 'advisor', 'size', 'name']:
            value = row.get(name)
            if type(value) is dict and value.get('ok') is False:
                for target, key in [(value, 'human'), (value['wire'], 'originalExpression'),
                                    (value['wire'], 'expressionWithBrokenPoint')]:
                    text = target[key]
                    if text is not None:
                        for rust, cpp in NATIVE_CALLS.items():
                            text = text.replace(rust, cpp)
                        target[key] = text
    return result
