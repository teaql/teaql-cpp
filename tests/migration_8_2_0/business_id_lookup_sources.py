"""Bind the exact ordinary outer-materialization runtime correction."""
import re

import sample_info_sources as parent
import module_factory_sources as foundation
from run_generator_compiler import ROOT, BASE, load_worker

PREDECESSOR = BASE / 'm6_business_id_lookup_runtime_predecessor.json'
PREDECESSOR_SHA256 = 'a01d42fe2b7e7836c251b26919c399bc2793b9604f6e68d2d06b468dc52e8e3c'
CANDIDATE = BASE / 'm6_business_id_lookup_runtime_candidate.json'
CANDIDATE_SHA256 = 'd5f234f58c051a91ab6f83c3540c757fb775a14fab03f7b24a530f3ea995ab4f'
MODIFIED = {'teaql_runtime/include/teaql/runtime/detail/data_service/entity_query.hpp'}


def transition(before, after, previous, additional):
    job = load_worker()
    job.require(before['schema'] == 'teaql.cpp.business_id_lookup_runtime_predecessor.v1'
        and before['production_sha256'] == previous and before['additional_sha256'] == additional
        and before['all_previous_children_terminal'] is True
        and before['semantic_acceptance_of_future_changes'] is False
        and before['whole_goal_complete'] is False, 'Preserve the complete prior terminal source state')
    for name, image in before['files'].items():
        job.require(type(name) is str and type(image['source']) is str
            and job.sha(image['source'].encode()) == image['sha256'], 'Keep every exact source preimage')
    for name in MODIFIED:
        job.require(before['files'][name]['sha256'] == previous[name],
                    'Bind the exact previous ordinary query owner')
    current = after['production_sha256']
    job.require(after['schema'] == 'teaql.cpp.business_id_lookup_runtime_candidate.v1'
        and after['parent_candidate_sha256'] == parent.CANDIDATE_SHA256
        and after['semantic_acceptance'] is False and after['whole_goal_complete'] is False
        and type(current) is dict and set(current) == set(previous)
        and after['production_added'] == []
        and type(after['production_modified']) is list and len(after['production_modified']) == 1
        and set(after['production_modified']) == MODIFIED
        and {name for name in current if current[name] != previous[name]} == MODIFIED
        and all(type(checksum) is str and re.fullmatch('[0-9a-f]{64}', checksum)
                for checksum in current.values()), 'Only the reviewed materialization owner may change')
    return current


def expected_sources():
    job = load_worker()
    previous, additional = parent.expected_sources()
    before, after = PREDECESSOR.read_bytes(), CANDIDATE.read_bytes()
    job.require(job.sha(before) == PREDECESSOR_SHA256 and job.sha(after) == CANDIDATE_SHA256,
                'Keep the immutable complete lookup runtime transition')
    return transition(job.strict_json(before), job.strict_json(after), previous, additional)


def current_sources():
    job = load_worker()
    expected = expected_sources()
    actual = {}
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    job.require(not path.is_symlink(), 'A production owner cannot be a symbolic alias')
                    actual[str(path.relative_to(ROOT))] = job.sha(path.read_bytes())
    job.require(actual == expected, 'Keep every reviewed current production owner exact')
    _, additional = parent.expected_sources()
    for name, checksum in additional.items():
        path = ROOT / name
        job.require(path.is_file() and not path.is_symlink() and job.sha(path.read_bytes()) == checksum,
                    'Preserve every inherited registration and module catalog')
    _, _, inherited = foundation.expected_sources()
    for name, checksum in inherited['original_data_sha256'].items():
        job.require(job.sha((ROOT / name).read_bytes()) == checksum, 'Keep original source data unchanged')
    foundation.predecessor_sources()
    return actual
