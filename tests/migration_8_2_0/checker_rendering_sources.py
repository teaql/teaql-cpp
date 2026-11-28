"""Bound the in-progress Context rendering transition to retained predecessors.

This validates source provenance, not semantic acceptance. Each execution retains
the complete current source map; a successful component checkpoint remains required.
"""
import base64
import gzip
import json

import checker_messages_sources as parent
from checker_messages_sources import ROOT, BASE, require, digest
from checker_messages_sources import (predecessor_sources, validate_package_cmake,
    ACCEPTANCE, CMAKE_PREDECESSOR_SHA256)

PREDECESSOR = BASE / 'checker_rendering_predecessor.json'
PREDECESSOR_SHA256 = '7fd02780bdf500b0bb8bd5ad9febf7e7f3de43d73b852f928047d901396124b7'
CANDIDATE = BASE / 'checker_rendering_candidate.json'
CANDIDATE_SHA256 = 'a264bcd67721465194c1376416901a119a6d271040b4afed92158d3a4fa6d5b5'
NAMES = ['CheckerMessageRequest', 'CheckerMessageRenderError', 'CheckerMessageRenderer',
         'StandardCheckerMessageRenderer']
ADDED = {
    'teaql_runtime/include/teaql/runtime/checker_message_renderer.hpp',
    'teaql_runtime/include/teaql/runtime/detail/checker_rendering.hpp',
    'teaql_runtime/src/checker_messages/rendering.cpp',
}


def originals():
    raw = PREDECESSOR.read_bytes()
    require(digest(raw) == PREDECESSOR_SHA256, 'Keep the complete rendering predecessor')
    predecessor = json.loads(raw)
    prior, _, _ = parent.expected_sources()
    checkpoint = BASE / 'checker_messages_foundation_checkpoint.json'
    require(digest(checkpoint.read_bytes()) == predecessor['prior_checkpoint_sha256']
        and json.loads(checkpoint.read_bytes())['production_sha256'] == prior
        and predecessor['production_sha256'] == prior
        and predecessor['semantic_acceptance_of_future_changes'] is False,
        'Keep qualified foundation evidence distinct from unfinished rendering')
    before = {}
    for name, item in predecessor['preimages'].items():
        body = gzip.decompress(base64.b64decode(item['gzip_base64'], validate=True))
        require(digest(body) == item['sha256'] and (name not in prior or digest(body) == prior[name]),
                'Preserve exact rendering predecessor bytes: ' + name)
        before[name] = body
    return prior, before


def expected_sources():
    prior, before = originals()
    raw = CANDIDATE.read_bytes()
    require(digest(raw) == CANDIDATE_SHA256, 'Preserve the reviewed complete rendering candidate')
    candidate = json.loads(raw)
    current = candidate['production_sha256']
    modified = {name for name, checksum in prior.items() if current.get(name) != checksum}
    require(candidate['semantic_acceptance'] is False and candidate['whole_goal_complete'] is False
        and set(current) == set(prior) | ADDED and set(candidate['production_added']) == ADDED
        and set(candidate['production_modified']) == modified and modified <= set(before),
        'Admit only the declared rendering owners and reviewed responsibility changes')
    return current, before, candidate


def validate_publication_cmake(body, expected_sha256):
    _, before, candidate = expected_sources()
    name = 'teaql_runtime/CMakeLists.txt'
    require(type(body) is bytes and digest(body) == candidate['additional_sha256'][name],
            'Keep the complete rendering source registration')
    restored = parent.remove_once(body, b'    src/checker_messages/rendering.cpp\n', name)
    require(restored == before[name], 'Keep every preceding CMake responsibility')
    return parent.validate_publication_cmake(restored, expected_sha256)


def validate_move_acceptance(name, body, old_checksum):
    if name not in ['docs/module_exports.json', 'modules/tests/teaql_runtime_lookup.cpp']:
        return parent.validate_move_acceptance(name, body, old_checksum)
    _, before, candidate = expected_sources()
    require(name in ACCEPTANCE and type(body) is bytes
        and digest(body) == candidate['additional_sha256'][name],
        'Keep the complete renderer exports and importing lookup')
    return parent.validate_move_acceptance(name, before[name], old_checksum)


def current_sources():
    sources, before, candidate = expected_sources()
    parent.predecessor_sources()
    current = {}
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    require(not path.is_symlink(), 'Production owners cannot be symbolic aliases')
                    current[str(path.relative_to(ROOT))] = digest(path.read_bytes())
    require(current == sources, 'Keep every complete reviewed rendering owner unchanged')
    for name, checksum in candidate['additional_sha256'].items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path.read_bytes()) == checksum,
                'Keep the complete rendering registrations and tools: ' + name)
    for name, checksum in candidate['original_data_sha256'].items():
        require(digest((parent.ROOT / name).read_bytes()) == checksum, 'Keep exact original message data')
    header = 'teaql_runtime/include/teaql/runtime.hpp'
    body = parent.remove_once((ROOT / header).read_bytes(),
        b'#include <teaql/runtime/checker_message_renderer.hpp>\n', header)
    for name in NAMES:
        body = parent.remove_once(body, ('using ::teaql::checker_messages::' + name + ';\n').encode(), header)
    require(body == before[header], 'Keep every preceding public declaration')
    module = 'teaql_runtime/src/lib.cppm'
    lookup = 'modules/tests/teaql_runtime_lookup.cpp'
    for path in [module, lookup]:
        body = (ROOT / path).read_bytes()
        for namespace in ['teaql::checker_messages', 'teaql::runtime::checker_messages']:
            for name in NAMES:
                body = parent.remove_once(body, ('using ::' + namespace + '::' + name + ';\n').encode(), path)
        require(body == before[path], 'Keep every preceding export and lookup')
    ledger = 'docs/module_exports.json'
    exports = json.loads((ROOT / ledger).read_bytes())
    for namespace in ['teaql::checker_messages', 'teaql::runtime::checker_messages']:
        for name in NAMES:
            item = exports['packages']['teaql_runtime'][namespace].pop(name)
            require(item == dict(kind='CXXRecordDecl',
                header='teaql_runtime/include/teaql/runtime/checker_message_renderer.hpp'),
                'Locate exactly the public renderer declarations')
    require(exports == json.loads(before[ledger]), 'Keep every preceding module catalog declaration')
    validate_publication_cmake((ROOT / 'teaql_runtime/CMakeLists.txt').read_bytes(), CMAKE_PREDECESSOR_SHA256)
    return current
