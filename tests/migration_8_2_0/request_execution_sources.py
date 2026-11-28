"""Bind the exact retained-ID empty-page runtime correction."""
import re

import business_id_lookup_sources as parent
import module_factory_sources as foundation
from run_generator_compiler import ROOT, BASE, load_worker

PREDECESSOR = BASE / 'm6_request_execution_runtime_predecessor.json'
PREDECESSOR_SHA256 = '1aa5d1f22a9753464e0abb17f7fc9869f9981e4c556e733b522ade1dcfe17f42'
CANDIDATE = BASE / 'm6_request_execution_runtime_candidate.json'
CANDIDATE_SHA256 = 'b0cf829fe528126eaf4a60ff962f80405ff259cd254878039d67a8069a81deac'
MODIFIED = {'teaql_runtime/include/teaql/runtime/detail/data_service/id_set_page.hpp',
    'teaql_runtime/include/teaql/runtime/detail/data_service/enhanced_entities.hpp'}


def transition(before, after, previous, additional):
    job = load_worker()
    job.require(before['schema'] == 'teaql.cpp.request_execution_runtime_predecessor.v1'
        and before['production_sha256'] == previous and before['additional_sha256'] == additional
        and before['all_previous_children_terminal'] is True
        and before['semantic_acceptance_of_future_changes'] is False
        and before['whole_goal_complete'] is False, 'Preserve the complete prior terminal source state')
    for name, image in before['files'].items():
        job.require(type(name) is str and type(image['source']) is str
            and job.sha(image['source'].encode()) == image['sha256'], 'Keep every exact source preimage')
    for name in MODIFIED:
        job.require(before['files'][name]['sha256'] == previous[name],
                    'Bind each exact previous pagination owner')
    current = after['production_sha256']
    job.require(after['schema'] == 'teaql.cpp.request_execution_runtime_candidate.v1'
        and after['parent_candidate_sha256'] == parent.CANDIDATE_SHA256
        and after['semantic_acceptance'] is False and after['whole_goal_complete'] is False
        and type(current) is dict and set(current) == set(previous)
        and after['production_added'] == []
        and type(after['production_modified']) is list and len(after['production_modified']) == 2
        and set(after['production_modified']) == MODIFIED
        and {name for name in current if current[name] != previous[name]} == MODIFIED
        and all(type(checksum) is str and re.fullmatch('[0-9a-f]{64}', checksum)
                for checksum in current.values()), 'Only the two reviewed empty-page owners may change')
    return current


def expected_sources():
    job = load_worker()
    previous = parent.expected_sources()
    _, additional = parent.parent.expected_sources()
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
    _, additional = parent.parent.expected_sources()
    for name, checksum in additional.items():
        path = ROOT / name
        job.require(path.is_file() and not path.is_symlink() and job.sha(path.read_bytes()) == checksum,
                    'Preserve every inherited registration and module catalog')
    _, _, inherited = foundation.expected_sources()
    for name, checksum in inherited['original_data_sha256'].items():
        job.require(job.sha((ROOT / name).read_bytes()) == checksum, 'Keep original source data unchanged')
    foundation.predecessor_sources()
    return actual
