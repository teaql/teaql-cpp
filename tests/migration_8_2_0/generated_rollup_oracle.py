"""Preserve complete original roll-up observations with exact native method names."""
import re

from query_publication_oracle import observations as publication_observations
from query_publication_execution_oracle import observations as execution_observations, CASES
from run_generator_compiler import load_worker

NATIVE_METHODS = {
    'roll_up_to_school': 'rollUpToSchool',
    'roll_up_to_school_with': 'rollUpToSchoolWith',
    'roll_up_to_platform': 'rollUpToPlatform',
    'roll_up_to_alternate_school_with': 'rollUpToAlternateSchoolWith',
}
PUBLICATION_METHODS = {
    'ordinary': (),
    'initial': ('roll_up_to_school',),
    'live_update': ('roll_up_to_school',),
    'clone_frozen': ('roll_up_to_school',),
    'second_update': ('roll_up_to_school',),
    'nested_update': ('roll_up_to_platform', 'roll_up_to_school'),
    'statistical_parent': ('roll_up_to_school_with',),
    'rebound_navigation': ('roll_up_to_school_with',),
    'business_filter_preserved': ('roll_up_to_school_with',),
    'repeated_target': ('roll_up_to_alternate_school_with', 'roll_up_to_school'),
}
EXECUTION_METHODS = {case: ('roll_up_to_school',) for case in CASES}


def native_observations(values, methods):
    job = load_worker()
    job.require(type(values) is list and len(values) == len(methods)
                and [row.get('id') for row in values if type(row) is dict] == list(methods),
                'Require every declared native-method case in its original order')
    result = []
    for original in values:
        row = original.copy()
        job.require(type(row.get('value')) is str, 'Require the complete original selection')
        declared = methods[row['id']]
        actual = re.findall(r'method: Some\("(roll_up_to_[^"\n]+)"\)', row['value'])
        job.require(sorted(actual) == sorted(declared)
                    and all('method: Some("' + cpp + '")' not in row['value']
                            for cpp in NATIVE_METHODS.values()),
                    'Require the exact original roll-up method occurrences before adaptation')
        for rust in declared:
            before = 'method: Some("' + rust + '")'
            after = 'method: Some("' + NATIVE_METHODS[rust] + '")'
            job.require(row['value'].count(before) == 1,
                        'Each declared original method must occur exactly once')
            row['value'] = row['value'].replace(before, after)
        result.append(row)
    return result


def publication(oracle, reference, source):
    return native_observations(publication_observations(oracle, reference, source),
                               PUBLICATION_METHODS)


def execution(oracle, reference, source):
    return native_observations(execution_observations(oracle, reference, source),
                               EXECUTION_METHODS)
