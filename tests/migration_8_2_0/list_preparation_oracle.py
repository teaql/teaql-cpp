"""Admit complete original Core preparation trees and exact outer-limit errors."""
from generated_query_oracle import validate_binding
from run_generator_compiler import load_worker

CASES = [f'outer_{ceiling}/{outer}/nested_{nested}' for ceiling in [10000, 20000]
         for outer in ['unlimited', 'zero', 'excess']
         for nested in ['unlimited', 'zero', 'ordinary', 'excess']]


def observations(oracle, reference, source):
    job = load_worker()
    probe = validate_binding(oracle, reference, source)
    job.require(probe == reference.get('maintainer_probe'),
                'Keep the complete sealed original Core preparation probe')
    values = probe['observation']
    job.require(type(values) is list and len(values) == len(CASES)
        and all(type(row) is dict and set(row) == {'id', 'before', 'value', 'error',
                'source_unchanged'} for row in values)
        and [row['id'] for row in values] == CASES,
        'Every complete original Core preparation tree is required')
    for row in values:
        ceiling = int(row['id'].split('/')[0].removeprefix('outer_'))
        excess = row['id'].split('/')[1] == 'excess'
        job.require(type(row['before']) is str and bool(row['before'])
                    and row['source_unchanged'] is True,
                    'Preparation must retain the complete unchanged original input')
        if excess:
            job.require(row['value'] is None and row['error'] ==
                f'QUERY_HARD_LIMIT_EXCEEDED: requested limit {ceiling + 1} exceeds hard limit {ceiling}',
                'Only the requested outer result is checked against its own ceiling')
        else:
            job.require(type(row['value']) is str and bool(row['value']) and row['error'] is None,
                        'Nested explicit limits remain independent business inputs')
    return values
