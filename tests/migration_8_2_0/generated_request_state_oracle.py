"""Require complete original public request state, including conversion and options."""
from generated_query_oracle import validate_binding
from run_generator_compiler import load_worker

CASES = ['default', 'comment', 'raw_sql', 'raw_filters', 'property', 'count',
         'named_count', 'aggregate_count', 'page_zero', 'page_number', 'page_overflow',
         'page_aliases', 'unlimited', 'continuous', 'id_set', 'stream', 'relation',
         'relation_filter', 'facet', 'enhance']
NATIVE_METHODS = {'named_count': ('count_as', 'countAs', 2),
                  'relation': ('select_school_with', 'selectSchoolWith', 3),
                  'facet': ('facet_by_school_as', 'facetBySchoolAs', 3)}


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    job.require(type(values) is list and len(values) == len(CASES)
        and all(type(value) is dict and set(value) == {'id', 'value'}
                and type(value['id']) is str and type(value['value']) is str
                and bool(value['value']) for value in values)
        and [value['id'] for value in values] == CASES,
        'Every complete original request state observation is required, without normalization')
    return values


def cpp_observations(oracle, reference, source):
    # QueryOperation stores the actual language-native entry point. The agreed
    # C++ application naming rule changes precisely these method spellings;
    # every other byte of all twenty original records remains authoritative.
    job = load_worker()
    values = [value.copy() for value in observations(oracle, reference, source)]
    for value in values:
        if value['id'] in NATIVE_METHODS:
            rust, cpp, count = NATIVE_METHODS[value['id']]
            before, after = ['method: Some("' + method + '")' for method in [rust, cpp]]
            job.require(value['value'].count(before) == count and after not in value['value'],
                        'Require each exact original native method occurrence before language adaptation')
            value['value'] = value['value'].replace(before, after)
    return values
