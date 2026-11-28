"""Admit the independent current Checker catalog/presentation owners and exports."""
import base64
import gzip
import json
from pathlib import Path

import m6_generated_checker_sources as parent
from m6_generated_checker_sources import ROOT, BASE, require, digest
from m6_generated_checker_sources import (predecessor_sources, validate_package_cmake,
    ACCEPTANCE, CMAKE_PREDECESSOR_SHA256)

PREDECESSOR = BASE / 'checker_messages_foundation_predecessor.json'
PREDECESSOR_SHA256 = 'f6032b7781bd7a53f58d54c4fd70d76b5aa7f426d6943248a9f5935363192727'
CANDIDATE = BASE / 'checker_messages_foundation_candidate.json'
CANDIDATE_SHA256 = '2915d8f0350245fca38d78b09a8487e383cdcbde203863bac10612497070c260'
NAMES = ['MessageShape', 'CheckerMessageWarning', 'warning_code', 'ordinal', 'MessageArguments',
         'MessageWarnings', 'MessageSelection', 'CheckerMessageCatalog', 'CheckerPresentationModel',
         'CheckerMessageOutput', 'CheckerPresentation']
ADDED = {'teaql_runtime/include/teaql/runtime/checker_messages.hpp',
         'teaql_runtime/include/teaql/runtime/detail/checker_message_data.hpp',
         'teaql_runtime/src/checker_messages/catalog.cpp',
         'teaql_runtime/src/checker_messages/presentation.cpp',
         'teaql_runtime/src/checker_messages/support.hpp'}
HEADER = 'teaql_runtime/include/teaql/runtime.hpp'
MODULE = 'teaql_runtime/src/lib.cppm'


def originals():
    raw = PREDECESSOR.read_bytes()
    require(digest(raw) == PREDECESSOR_SHA256, 'Keep the complete Checker message predecessor')
    predecessor = json.loads(raw)
    prior, _ = parent.expected_sources()
    checkpoint = BASE / 'm6_generated_checker_checkpoint.json'
    require(digest(checkpoint.read_bytes()) == predecessor['prior_checkpoint_sha256']
        and json.loads(checkpoint.read_bytes())['production_sha256'] == prior
        and predecessor['production_sha256'] == prior
        and predecessor['semantic_acceptance_of_future_changes'] is False,
        'Keep the qualified 489-owner predecessor distinct from new behavior')
    before = {}
    for name, item in predecessor['preimages'].items():
        body = gzip.decompress(base64.b64decode(item['gzip_base64'], validate=True))
        require(digest(body) == item['sha256'], 'Preserve exact predecessor bytes: ' + name)
        before[name] = body
    require(digest(before[HEADER]) == prior[HEADER] and digest(before[MODULE]) == prior[MODULE],
            'Require the preceding public and module owners')
    return prior, before


def expected_sources():
    prior, before = originals()
    raw = CANDIDATE.read_bytes()
    require(digest(raw) == CANDIDATE_SHA256, 'Keep the complete reviewed Checker message candidate')
    candidate = json.loads(raw)
    current = candidate['production_sha256']
    require(candidate['semantic_acceptance'] is False and candidate['whole_goal_complete'] is False
        and set(current) == set(prior) | ADDED
        and set(candidate['production_added']) == ADDED
        and set(candidate['production_modified']) == {HEADER, MODULE}
        and all(current[name] == checksum for name, checksum in prior.items()
                if name not in {HEADER, MODULE}), 'Do not alter existing runtime functions')
    return current, before, candidate


def remove_once(body, insertion, label):
    require(body.count(insertion) == 1, 'Require exactly one new registration: ' + label)
    return body.replace(insertion, b'')


def validate_publication_cmake(body, expected_sha256):
    _, before, candidate = expected_sources()
    name = 'teaql_runtime/CMakeLists.txt'
    require(type(body) is bytes and digest(body) == candidate['additional_sha256'][name],
            'Keep the complete current Runtime source registration')
    insertion = b'    src/checker_messages/catalog.cpp\n    src/checker_messages/presentation.cpp\n'
    restored = remove_once(body, insertion, name)
    require(restored == before[name], 'Keep every preceding CMake responsibility')
    return parent.validate_publication_cmake(restored, expected_sha256)


def validate_move_acceptance(name, data, old_checksum):
    if name not in ['docs/module_exports.json', 'modules/tests/teaql_runtime_lookup.cpp']:
        return parent.validate_move_acceptance(name, data, old_checksum)
    _, before, candidate = expected_sources()
    require(name in ACCEPTANCE and type(data) is bytes
        and digest(data) == candidate['additional_sha256'][name],
        'Keep the exact current message exports and isolated lookup')
    return parent.validate_move_acceptance(name, before[name], old_checksum)


def current_sources():
    sources, before, candidate = expected_sources()
    parent.predecessor_sources()
    actual = set()
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    require(not path.is_symlink(), 'A production owner cannot be a symbolic alias')
                    actual.add(str(path.relative_to(ROOT)))
    require(actual == set(sources), 'Keep every reviewed owner and no undeclared source additions')
    for name, checksum in {**sources, **candidate['additional_sha256']}.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path.read_bytes()) == checksum,
                'An unqualified Checker message input changed: ' + name)
    for name, checksum in candidate['original_data_sha256'].items():
        require(digest((parent.ROOT / name).read_bytes()) == checksum, 'Keep exact original message data')
    body = (ROOT / HEADER).read_bytes()
    body = remove_once(body, b'#include <teaql/runtime/checker_messages.hpp>\n', HEADER)
    alias = '\nnamespace teaql::runtime::checker_messages {\n' + ''.join(
        'using ::teaql::checker_messages::' + name + ';\n' for name in NAMES) + '}\n'
    require(remove_once(body, alias.encode(), HEADER) == before[HEADER], 'Keep all previous public declarations')
    module = (ROOT / MODULE).read_bytes()
    lookup_path = 'modules/tests/teaql_runtime_lookup.cpp'
    lookup = (ROOT / lookup_path).read_bytes()
    for namespace, suffix in [('teaql::checker_messages', 'root'), ('teaql::runtime::checker_messages', 'runtime')]:
        names = ''.join('using ::' + namespace + '::' + name + ';\n' for name in NAMES)
        module = remove_once(module, ('\nexport namespace ' + namespace + ' {\n' + names + '}\n').encode(), MODULE)
        lookup = remove_once(lookup, ('\nnamespace migration_8_2_0_checker_messages_' + suffix
            + ' {\n' + names + '}\n').encode(), lookup_path)
    require(module == before[MODULE] and lookup == before[lookup_path], 'Keep every prior export and lookup')
    cmake = 'teaql_runtime/CMakeLists.txt'
    insertion = b'    src/checker_messages/catalog.cpp\n    src/checker_messages/presentation.cpp\n'
    require(remove_once((ROOT / cmake).read_bytes(), insertion, cmake) == before[cmake],
            'Register new owners without changing existing build responsibilities')
    parent.validate_publication_cmake(before[cmake], parent.CMAKE_PREDECESSOR_SHA256)
    ignore = '.clang-format-ignore'
    require(remove_once((ROOT / ignore).read_bytes(),
        b'teaql_runtime/include/teaql/runtime/detail/checker_message_data.hpp\n', ignore) == before[ignore],
        'Only the exact generated data asset is added to format exclusions')
    ledger_path = 'docs/module_exports.json'
    old = json.loads(before[ledger_path])
    current = json.loads((ROOT / ledger_path).read_bytes())
    for namespace in ['teaql::checker_messages', 'teaql::runtime::checker_messages']:
        exports = current['packages']['teaql_runtime'].pop(namespace)
        require(set(exports) == set(NAMES) and all(item['header'] ==
            'teaql_runtime/include/teaql/runtime/checker_messages.hpp' for item in exports.values()),
            'Locate exactly the new current public message declarations')
    require(current == old, 'Keep the complete seven-module predecessor catalog')
    return sources
