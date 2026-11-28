"""Require all original helper, leaf and inherited matching observations."""
from generated_query_oracle import validate_binding
from run_generator_compiler import load_worker

CASES = ['absent', 'version', 'version_between', 'version_null', 'version_not_null',
         'ordinary', 'empty_and', 'top_alternatives', 'nested_and', 'nested_or',
         'version_identity', 'reversed_version', 'case_sensitive', 'leaf_criteria',
         'leaf_ids', 'leaf_ignores_noncriteria', 'family_ids', 'family_alternatives']
NULL_CASES = {'absent', 'version', 'version_between', 'version_null', 'version_not_null', 'empty_and'}


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    job.require(type(values) is list and len(values) == len(CASES)
        and all(type(value) is dict and set(value) == {'id', 'value'}
                and type(value['id']) is str
                and (value['value'] is None if value['id'] in NULL_CASES else
                     type(value['value']) is str and bool(value['value'])) for value in values)
        and [value['id'] for value in values] == CASES,
        'Every complete original matching observation is required, without case filtering')
    return values


def generated_observations(oracle, reference, source):
    # The preceding complete runtime/helper comparison retains all eighteen.
    # This separate interface check observes all five generated request cases.
    return observations(oracle, reference, source)[13:]
