"""Admit complete original public parent-execution publication observations."""
from generated_query_oracle import validate_binding
from run_generator_compiler import load_worker

CASES = ['purpose_staged', 'future_created', 'future_dropped', 'executed_list',
         'executed_rows', 'executed_count', 'executed_exists', 'executed_first',
         'executed_one', 'executed_stream', 'invalid_comment_before', 'invalid_comment_after']
OUTCOMES = ['not_polled', 'not_polled', 'dropped', 'error', 'error', 'error',
            'error', 'error', 'error', 'ok', 'not_polled', 'panic:query comment must not be empty']


def observations(oracle, reference, source):
    job = load_worker()
    probe = validate_binding(oracle, reference, source)
    job.require(probe == reference.get('maintainer_probe'),
        'Execution observations must be the sealed reference probe, including its complete output')
    values = probe['observation']
    job.require(type(values) is list and len(values) == len(CASES)
        and all(type(row) is dict and set(row) == {'id', 'value', 'outcome'}
                and type(row['id']) is str and type(row['value']) is str
                and bool(row['value']) and type(row['outcome']) is str for row in values)
        and [row['id'] for row in values] == CASES
        and [row['outcome'] for row in values] == OUTCOMES,
        'Every execution phase, full raw selection and declared outcome is required')
    return values
