"""Admit only the shared generated Checker helper extension after qualified JSON."""
import base64
import gzip
import json
from pathlib import Path

import m6_generated_expression_sources as parent
from m6_generated_expression_sources import (ROOT, BASE, require, digest, predecessor_sources,
    validate_package_cmake, validate_publication_cmake, validate_move_acceptance, ACCEPTANCE,
    CMAKE_PREDECESSOR_SHA256)

PREDECESSOR = BASE / 'm6_generated_checker_predecessor.json'
PREDECESSOR_SHA256 = '5b833c0664e5eab7ecbdf715315087f6b19ac478db628ea01fba4ef5154734a5'
HEADER = 'teaql_runtime/include/teaql/runtime/generated_checker.hpp'
HEADER_SHA256 = '8ccd2c2112669787c159e828db0028a7afc1df0d07b2dcc1d298f2b2150baa6d'


def expected_sources():
    data = PREDECESSOR.read_bytes()
    require(digest(data) == PREDECESSOR_SHA256, 'Preserve the complete generated Checker predecessor')
    value = json.loads(data)
    expected, _ = parent.expected_sources()
    checkpoint = BASE / 'm6_json_configuration_batch_checkpoint.json'
    require(digest(Path(parent.__file__).read_bytes()) == value['prior_guard_sha256']
        and digest(checkpoint.read_bytes()) == value['prior_checkpoint_sha256']
        and json.loads(checkpoint.read_bytes())['production_sha256'] == expected
        and value['production_sha256'] == expected
        and value['semantic_acceptance_of_future_changes'] is False
        and set(value['preimages']) == {HEADER}, 'Keep the complete qualified production predecessor')
    item = value['preimages'][HEADER]
    before = gzip.decompress(base64.b64decode(item['gzip_base64'], validate=True))
    require(digest(before) == item['sha256'] == expected[HEADER], 'Require the exact previous helper owner')
    expected[HEADER] = HEADER_SHA256
    return expected, before


def current_sources():
    sources, before = expected_sources()
    predecessor_sources()
    actual = set()
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    require(not path.is_symlink(), 'A production owner cannot be a symbolic alias')
                    actual.add(str(path.relative_to(ROOT)))
    require(actual == set(sources), 'Do not add an unqualified Checker owner')
    for name, checksum in sources.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path.read_bytes()) == checksum,
                'An unqualified generated Checker source changed: ' + name)
    body = (ROOT / HEADER).read_bytes()
    start = body.index(b'    template <class Fields>\n')
    end = body.index(b'    template <class Base, class Logic>\n', start)
    restored = (body[:start] + body[end:]).replace(b'#include <algorithm>\n#include <cmath>\n', b'')
    require(restored == before, 'Retain every previous helper and function body unchanged')
    _, outputs, _ = parent.parent.transition()
    _, earlier = parent.parent.parent.transition()
    for name, data in {**earlier, **outputs}.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and path.read_bytes() == data,
                'Preserve qualified Core/Runtime registrations: ' + name)
    validate_publication_cmake((ROOT / 'teaql_runtime/CMakeLists.txt').read_bytes(), CMAKE_PREDECESSOR_SHA256)
    return sources
