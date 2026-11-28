"""Admit actual SQLite outcomes and full statements across live-target start times."""
from generated_query_oracle import validate_binding
from run_generator_compiler import load_worker

CASES = ['unchanged_target', 'changed_before_poll']


def observations(oracle, reference, source):
    job = load_worker()
    probe = validate_binding(oracle, reference, source)
    job.require(probe == reference.get('maintainer_probe'), 'Retain the sealed actual SQLite probe')
    values = probe['observation']
    job.require(type(values) is list and len(values) == 2
        and all(type(row) is dict and set(row) == {'id', 'before_poll_statements', 'counts', 'sql'}
                and type(row['id']) is str and type(row['before_poll_statements']) is int
                and row['before_poll_statements'] == 0 and type(row['counts']) is list
                and all(type(value) is int and value >= 0 for value in row['counts'])
                and type(row['sql']) is list and bool(row['sql'])
                and all(type(sql) is str and bool(sql) for sql in row['sql']) for row in values)
        and [row['id'] for row in values] == CASES
        and [row['counts'] for row in values] == [[2], []],
        'Require both actual SQLite outcomes and every full statement without normalization')
    return values
