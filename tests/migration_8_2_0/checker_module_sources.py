"""Admit only passive-model storage and source-ordered RuntimeModule installation."""
import base64
import gzip
import json

import checker_rendering_sources as parent
from checker_rendering_sources import ROOT, BASE, require, digest
from checker_rendering_sources import (predecessor_sources, validate_package_cmake,
    validate_publication_cmake, validate_move_acceptance, ACCEPTANCE, CMAKE_PREDECESSOR_SHA256)

PREDECESSOR = BASE / 'checker_module_predecessor.json'
PREDECESSOR_SHA256 = '491b3e8e647e1aab1b51bc1a9ce08aa26ed31be4b5ac42c57712009afa4c4da1'
CANDIDATE = BASE / 'checker_module_candidate.json'
CANDIDATE_SHA256 = '48a8204dcc017204073b27a6f63453b553fdd3e901c28e981e8d7318073a6c51'
MODIFIED = {'teaql_runtime/include/teaql/runtime/module.hpp', 'teaql_runtime/src/schema.cpp'}


def expected_sources():
    raw = PREDECESSOR.read_bytes()
    require(digest(raw) == PREDECESSOR_SHA256, 'Keep the complete module predecessor')
    predecessor = json.loads(raw)
    prior, _, old_candidate = parent.expected_sources()
    checkpoint = BASE / 'checker_rendering_checkpoint.json'
    require(digest(checkpoint.read_bytes()) == predecessor['prior_checkpoint_sha256']
        and json.loads(checkpoint.read_bytes())['production_sha256'] == prior
        and predecessor['production_sha256'] == prior
        and predecessor['semantic_acceptance_of_future_changes'] is False
        and set(predecessor['preimages']) == MODIFIED,
        'Preserve the qualified rendering predecessor and exact module owners')
    before = {}
    for name, item in predecessor['preimages'].items():
        body = gzip.decompress(base64.b64decode(item['gzip_base64'], validate=True))
        require(digest(body) == item['sha256'] == prior[name], 'Preserve module preimages')
        before[name] = body
    raw = CANDIDATE.read_bytes()
    require(digest(raw) == CANDIDATE_SHA256, 'Keep the complete module candidate')
    candidate = json.loads(raw)
    current = candidate['production_sha256']
    require(candidate['semantic_acceptance'] is False and candidate['whole_goal_complete'] is False
        and set(current) == set(prior) and candidate['production_added'] == []
        and set(candidate['production_modified']) == MODIFIED
        and {name for name in prior if prior[name] != current[name]} == MODIFIED
        and candidate['additional_sha256'] == old_candidate['additional_sha256']
        and candidate['original_data_sha256'] == old_candidate['original_data_sha256'],
        'Only the two reviewed module owners may change')
    return current, before, candidate


def current_sources():
    sources, _, candidate = expected_sources()
    actual = {}
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    require(not path.is_symlink(), 'A production owner cannot be a symbolic alias')
                    actual[str(path.relative_to(ROOT))] = digest(path.read_bytes())
    require(actual == sources, 'Keep every complete reviewed module/runtime owner unchanged')
    for name, checksum in candidate['additional_sha256'].items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path.read_bytes()) == checksum,
                'Preserve preceding registrations and tools: ' + name)
    for name, checksum in candidate['original_data_sha256'].items():
        require(digest((parent.ROOT / name).read_bytes()) == checksum, 'Keep exact original message data')
    parent.predecessor_sources()
    return actual
