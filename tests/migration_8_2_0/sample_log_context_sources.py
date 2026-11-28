"""Bind the three-owner SQL log Context follow-up without claiming semantic parity."""
import base64
import gzip

import module_factory_sources as parent
from run_generator_compiler import ROOT, BASE, load_worker

PREDECESSOR = BASE / 'm6_sample_log_context_predecessor.json'
PREDECESSOR_SHA256 = '0af7164b9bbea9c1c6c1bfad25aaad0dc22a3ee1324f0aa867ad64e26ca1864f'
CANDIDATE = BASE / 'm6_sample_log_context_candidate.json'
CANDIDATE_SHA256 = 'b427e41e9af126d1da115c8e4ba2667306912e7c7a702cc115dbf5716c992752'
MODIFIED = {'teaql_runtime/src/audit_privacy.cpp','teaql_runtime/src/logging.cpp',
            'teaql_data_service/include/teaql/data_service/sql_log_debug.hpp'}


def transition(predecessor, candidate, previous):
    job = load_worker()
    job.require(predecessor['production_sha256'] == previous
        and predecessor['parent_candidate_sha256'] == parent.CANDIDATE_SHA256
        and predecessor['semantic_acceptance_of_future_changes'] is False
        and set(predecessor['preimages']) == MODIFIED, 'Preserve the complete qualified runtime predecessor')
    for name,item in predecessor['preimages'].items():
        raw = gzip.decompress(base64.b64decode(item['gzip_base64'],validate=True))
        job.require(job.sha(raw) == item['sha256'] == previous[name], 'Preserve each exact source preimage')
    current = candidate['production_sha256']
    job.require(candidate['schema'] == 'teaql.cpp.sample_log_context_candidate.v1'
        and candidate['semantic_acceptance'] is False and candidate['whole_goal_complete'] is False
        and set(current) == set(previous) and candidate['production_added'] == []
        and type(candidate['production_modified']) is list
        and len(candidate['production_modified']) == len(MODIFIED)
        and set(candidate['production_modified']) == MODIFIED
        and {name for name in current if current[name] != previous[name]} == MODIFIED,
        'Only the three reviewed SQL projection/debug owners may change')
    return current


def expected_sources():
    job = load_worker()
    old,_,_ = parent.expected_sources()
    before,after = PREDECESSOR.read_bytes(),CANDIDATE.read_bytes()
    job.require(job.sha(before) == PREDECESSOR_SHA256 and job.sha(after) == CANDIDATE_SHA256,
                'Keep immutable complete SQL Context source transition evidence')
    return transition(job.strict_json(before),job.strict_json(after),old)


def current_sources():
    job = load_worker()
    expected = expected_sources()
    actual = {}
    for package in ['teaql_memory','teaql_async','teaql_core','teaql_data_service',
                    'teaql_sql','teaql_runtime','teaql_provider_sqlite']:
        for directory in ['include','src']:
            for path in (ROOT/package/directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp','.hpp','.cppm']:
                    job.require(not path.is_symlink(), 'A production owner cannot be a symbolic alias')
                    actual[str(path.relative_to(ROOT))] = job.sha(path.read_bytes())
    job.require(actual == expected, 'Keep all complete reviewed runtime owners exact')
    _,_,inherited = parent.expected_sources()
    for name,checksum in inherited['additional_sha256'].items():
        path = ROOT/name
        job.require(path.is_file() and not path.is_symlink() and job.sha(path.read_bytes()) == checksum,
                    'Preserve every inherited registration and tool')
    for name,checksum in inherited['original_data_sha256'].items():
        job.require(job.sha((ROOT/name).read_bytes()) == checksum, 'Preserve original source data')
    parent.predecessor_sources()
    return actual
