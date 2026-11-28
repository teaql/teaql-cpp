"""Bind the exact one-owner generated query delegation source transition."""
import sample_log_context_sources as parent
from run_generator_compiler import ROOT, BASE, load_worker

PREDECESSOR = BASE / 'm6_generated_query_observation_predecessor.json'
PREDECESSOR_SHA256 = '4f166293032f5ea7dbfcce1d88cd18f6d10b325d1389e73b002999b8795f6d93'
CANDIDATE = BASE / 'm6_generated_query_observation_candidate.json'
CANDIDATE_SHA256 = 'd5972ebfbb1b63493bfc650787fa503aab5ee67f48415bd236cbb6b77ac66e6a'
MODIFIED = {'teaql_runtime/include/teaql/runtime/generated_service_executor.hpp'}


def transition(predecessor, candidate, previous):
    job = load_worker()
    job.require(predecessor['production_sha256'] == previous
        and predecessor['all_raw_children_terminal'] is True,
        'Preserve the complete prior qualified source state and terminal raw experiments')
    for name in MODIFIED:
        image = predecessor['files'][str(ROOT / name)]
        job.require(job.sha(image['source'].encode()) == image['sha256'] == previous[name],
                    'Preserve the exact historical/default adapter source preimage')
    current = candidate['production_sha256']
    job.require(candidate['schema'] == 'teaql.cpp.generated_query_observation_candidate.v1'
        and candidate['parent_candidate_sha256'] == parent.CANDIDATE_SHA256
        and candidate['semantic_acceptance'] is False and candidate['whole_goal_complete'] is False
        and set(current) == set(previous) and candidate['production_added'] == []
        and type(candidate['production_modified']) is list
        and len(candidate['production_modified']) == 1
        and set(candidate['production_modified']) == MODIFIED
        and {name for name in current if current[name] != previous[name]} == MODIFIED,
        'Only the one reviewed generated query delegation owner may change')
    return current


def expected_sources():
    job = load_worker()
    previous = parent.expected_sources()
    before, after = PREDECESSOR.read_bytes(), CANDIDATE.read_bytes()
    job.require(job.sha(before) == PREDECESSOR_SHA256 and job.sha(after) == CANDIDATE_SHA256,
                'Keep immutable complete generated query source transition evidence')
    return transition(job.strict_json(before), job.strict_json(after), previous)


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
    job.require(actual == expected, 'Keep all complete reviewed generated-query runtime owners exact')
    _, _, inherited = parent.parent.expected_sources()
    for name, checksum in inherited['additional_sha256'].items():
        path = ROOT / name
        job.require(path.is_file() and not path.is_symlink() and job.sha(path.read_bytes()) == checksum,
                    'Preserve every inherited registration and tool')
    for name, checksum in inherited['original_data_sha256'].items():
        job.require(job.sha((ROOT / name).read_bytes()) == checksum, 'Preserve original source data')
    parent.parent.predecessor_sources()
    return actual
