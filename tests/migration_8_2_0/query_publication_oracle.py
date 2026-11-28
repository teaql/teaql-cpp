"""Require complete original public snapshots and unchanged private helper execution."""
from generated_query_oracle import validate_binding
from run_generator_compiler import load_worker

CASES = ['ordinary', 'initial', 'live_update', 'clone_frozen', 'second_update',
         'nested_update', 'statistical_parent', 'rebound_navigation',
         'business_filter_preserved', 'repeated_target']
PRIVATE_TESTS = sorted(['tests::ordinary_selection_has_no_shared_state_requirement',
    'tests::repeated_target_is_frozen_once_per_resolution', 'tests::cycles_fail_before_query_execution',
    'tests::grouped_parent_is_never_used_as_an_identity_subquery', 'tests::mismatched_parent_is_rejected',
    'tests::independent_relation_filter_metadata_survives_navigation'])


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    private = oracle.get('private_rollup_tests')
    job.require(type(private) is dict and private == reference.get('private_rollup_tests')
        and type(private.get('passed')) is int and private['passed'] == 6
        and private.get('names') == PRIVATE_TESTS
        and private.get('source_member') == 'lib/src/rollup_support.rs'
        and type(private.get('source')) is str
        and job.sha(private['source'].encode()) == private.get('source_sha256')
            == oracle['original_sources_before'].get('lib/src/rollup_support.rs')
        and type(private.get('artifacts')) is dict
        and len(private['artifacts']) == 4
        and all(private['artifacts'].get(path) == checksum
                for path, checksum in oracle['observer_artifacts'].items())
        and len(set(private['artifacts']) - set(oracle['observer_artifacts'])) == 1,
        'Every unchanged original private roll-up test and exact artifact closure is required')
    job.require(type(values) is list and len(values) == len(CASES)
        and all(type(row) is dict and set(row) == {'id', 'value'}
                and type(row['id']) is str and type(row['value']) is str and bool(row['value'])
                for row in values)
        and [row['id'] for row in values] == CASES,
        'All complete original publication snapshots are required without normalization')
    return values
