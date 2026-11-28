"""Admit destination-owned default registrations without changing borrowed resource lifetimes."""
import base64
import gzip
import json

import checker_module_sources as parent
from checker_module_sources import ROOT, BASE, require, digest
from checker_module_sources import (predecessor_sources, validate_package_cmake,
    validate_publication_cmake, validate_move_acceptance, ACCEPTANCE, CMAKE_PREDECESSOR_SHA256)

PREDECESSOR = BASE / 'module_factory_predecessor.json'
PREDECESSOR_SHA256 = '634569a996675ebfa614b38ee514bdbe2a7590adef6630f4bf4b73b62958477c'
CANDIDATE = BASE / 'module_factory_override_candidate.json'
CANDIDATE_SHA256 = '69c45ebf300bc16de48691e856425aa0f52c4e93c94fa93fc56e9b38707cfada'
MODIFIED = {'teaql_runtime/include/teaql/runtime/module.hpp', 'teaql_runtime/src/schema.cpp',
    'teaql_runtime/include/teaql/runtime/checker.hpp', 'teaql_runtime/include/teaql/runtime/behavior.hpp'}


def expected_sources():
    raw = PREDECESSOR.read_bytes()
    require(digest(raw) == PREDECESSOR_SHA256, 'Keep the complete module predecessor')
    predecessor = json.loads(raw)
    prior, _, old_candidate = parent.expected_sources()
    checkpoint = BASE / 'checker_module_checkpoint.json'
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
    initial_path = BASE / 'module_factory_candidate.json'
    require(digest(initial_path.read_bytes()) ==
        'dea02991fa59fc884e2fb814fab7b0e1b4039a55d3fffe63ef352ad469b0c9eb',
        'Keep the initial destination-factory candidate')
    initial = json.loads(initial_path.read_bytes())
    transition_path = BASE / 'module_factory_override_predecessor.json'
    require(digest(transition_path.read_bytes()) ==
        '1bc799c8cc367b46acf3bdf25437f54e0df1ae561215daf4a4e8fbdcf5be05b5',
        'Keep the exact override callback predecessor')
    transition = json.loads(transition_path.read_bytes())
    changed = {'teaql_runtime/include/teaql/runtime/module.hpp',
               'teaql_runtime/include/teaql/runtime/checker.hpp'}
    require(transition['prior_candidate_sha256'] == digest(initial_path.read_bytes())
        and set(current) == set(initial['production_sha256'])
        and {name for name in current if current[name] != initial['production_sha256'][name]} == changed,
        'Only explicit-registration callback mechanics may change after the initial candidate')
    for name in changed:
        item = transition['preimages'][name]
        body = gzip.decompress(base64.b64decode(item['gzip_base64'], validate=True))
        require(digest(body) == item['sha256'] == initial['production_sha256'][name],
                'Preserve the exact preliminary factory implementation')
    require(candidate['semantic_acceptance'] is False and candidate['whole_goal_complete'] is False
        and set(current) == set(prior) and candidate['production_added'] == []
        and set(candidate['production_modified']) == MODIFIED
        and {name for name in prior if prior[name] != current[name]} == MODIFIED
        and candidate['additional_sha256'] == old_candidate['additional_sha256']
        and candidate['original_data_sha256'] == old_candidate['original_data_sha256'],
        'Only the four reviewed factory owners may change')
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
