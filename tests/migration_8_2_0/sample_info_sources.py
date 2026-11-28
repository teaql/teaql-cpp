"""Bind the exact sample Info runtime and module-catalog source extension."""
import re

import generated_query_observation_sources as parent
import module_factory_sources as foundation
from run_generator_compiler import ROOT, BASE, load_worker

PREDECESSOR = BASE / 'm6_sample_info_predecessor.json'
PREDECESSOR_SHA256 = 'cb4aeca92c92df73fadc6afb272a578e99ad56abf9b10c5a3798a9f4c6e5bf9b'
CANDIDATE = BASE / 'm6_sample_info_candidate.json'
CANDIDATE_SHA256 = '8974a002198dab393080f36e9e8dce9f5e37b5143600fb76a81d327f758abcc4'
MODIFIED = {'teaql_runtime/include/teaql/runtime/sample_data_logging.hpp',
            'teaql_runtime/include/teaql/runtime/generated_sample_data.hpp',
            'teaql_runtime/include/teaql/runtime.hpp', 'teaql_runtime/src/lib.cppm'}
ADDITIONAL = {'docs/module_exports.json', 'modules/tests/teaql_runtime_lookup.cpp'}


def transition(predecessor, candidate, previous, additional):
    job = load_worker()
    job.require(predecessor['schema'] == 'teaql.cpp.sample_info_predecessor.v1'
        and predecessor['production_sha256'] == previous
        and predecessor['additional_sha256'] == additional
        and predecessor['all_previous_children_terminal'] is True
        and predecessor['semantic_acceptance_of_future_changes'] is False
        and predecessor['whole_goal_complete'] is False,
        'Preserve the complete previously qualified source state and terminal child evidence')
    for name, image in predecessor['files'].items():
        job.require(type(name) is str and type(image['source']) is str
            and job.sha(image['source'].encode()) == image['sha256'], 'Keep every exact source preimage')
    for name in MODIFIED | ADDITIONAL:
        expected = previous[name] if name in MODIFIED else additional[name]
        job.require(predecessor['files'][name]['sha256'] == expected,
                    'Bind the exact old runtime and catalog owner before extension')
    current, current_additional = candidate['production_sha256'], candidate['additional_sha256']
    job.require(candidate['schema'] == 'teaql.cpp.sample_info_candidate.v1'
        and candidate['parent_candidate_sha256'] == parent.CANDIDATE_SHA256
        and candidate['semantic_acceptance'] is False and candidate['whole_goal_complete'] is False
        and type(current) is dict and set(current) == set(previous)
        and candidate['production_added'] == []
        and type(candidate['production_modified']) is list and len(candidate['production_modified']) == 4
        and set(candidate['production_modified']) == MODIFIED
        and {name for name in current if current[name] != previous[name]} == MODIFIED
        and type(current_additional) is dict and set(current_additional) == set(additional)
        and type(candidate['additional_modified']) is list and len(candidate['additional_modified']) == 2
        and set(candidate['additional_modified']) == ADDITIONAL
        and {name for name in additional if current_additional[name] != additional[name]} == ADDITIONAL
        and all(type(checksum) is str and re.fullmatch('[0-9a-f]{64}', checksum)
                for checksum in [*current.values(), *current_additional.values()]),
        'Only the four runtime/export owners and two matching catalog/lookup owners may change')
    return current, current_additional


def expected_sources():
    job = load_worker()
    previous = parent.expected_sources()
    _, _, inherited = foundation.expected_sources()
    before, after = PREDECESSOR.read_bytes(), CANDIDATE.read_bytes()
    job.require(job.sha(before) == PREDECESSOR_SHA256 and job.sha(after) == CANDIDATE_SHA256,
                'Keep the immutable complete sample Info source transition')
    return transition(job.strict_json(before), job.strict_json(after), previous, inherited['additional_sha256'])


def current_sources():
    job = load_worker()
    expected, additional = expected_sources()
    actual = {}
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    job.require(not path.is_symlink(), 'A production owner cannot be a symbolic alias')
                    actual[str(path.relative_to(ROOT))] = job.sha(path.read_bytes())
    job.require(actual == expected, 'Keep the complete reviewed sample Info runtime owners exact')
    for name, checksum in additional.items():
        path = ROOT / name
        job.require(path.is_file() and not path.is_symlink() and job.sha(path.read_bytes()) == checksum,
                    'Preserve all inherited registrations and exact catalog extensions')
    _, _, inherited = foundation.expected_sources()
    for name, checksum in inherited['original_data_sha256'].items():
        job.require(job.sha((ROOT / name).read_bytes()) == checksum, 'Keep original source data unchanged')
    foundation.predecessor_sources()
    return actual
