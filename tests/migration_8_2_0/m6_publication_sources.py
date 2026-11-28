"""Admit the separate Context-owned publication implementation and its source registration."""
import base64
import gzip
import json
from pathlib import Path

import m6_query_domain_sources as parent
from m6_query_domain_sources import predecessor_sources, validate_package_cmake, require, digest
from run_generator_compiler import ROOT, BASE

PREDECESSOR = BASE / 'm6_publication_predecessor.json'
PREDECESSOR_SHA256 = 'c615482bd965ee05a4b614ef198c5b920d0a6299f71657ab5eb0df0761f30fde'
OWNERS = {
    'teaql_runtime/include/teaql/runtime/detail/query_publication.hpp': '1a9430529ea51125471213057c096dfe642c2618aed89aaa5b7593bd2cbc2cb9',
    'teaql_runtime/src/query_publication.cpp': 'b594b724aa0afed7af41e669540ddd999e2b4713b1ea760e127e12c84a676538'}


def predecessor():
    data = PREDECESSOR.read_bytes()
    require(digest(data) == PREDECESSOR_SHA256, 'Preserve the executed publication predecessor')
    value = json.loads(data)
    checkpoint = BASE / 'm6_query_domains_checkpoint.json'
    require(digest(checkpoint.read_bytes()) == value['preceding_checkpoint_sha256']
        and digest(Path(parent.__file__).read_bytes()) == value['preceding_guard_sha256']
        and value['production_sha256'] == json.loads(checkpoint.read_bytes())['production_sha256']
        and value['semantic_acceptance_of_future_changes'] is False,
        'Keep source admission distinct from publication semantic acceptance')
    return value


def expected_cmake():
    value = predecessor()
    data = gzip.decompress(base64.b64decode(value['cmake_gzip_base64'], validate=True))
    require(digest(data) == value['cmake_sha256'], 'Preserve the exact runtime source registration')
    marker = b'add_library(teaql_runtime\n'
    require(data.count(marker) == 1, 'Require the original runtime target')
    return data.replace(marker, marker + b'    src/query_publication.cpp\n', 1)


def validate_publication_cmake(data, checksum):
    require(type(data) is bytes and checksum == predecessor()['cmake_sha256']
        and data == expected_cmake(), 'Only the new runtime source may be registered')


def current_sources():
    sources = predecessor()['production_sha256'].copy()
    require(not set(sources).intersection(OWNERS), 'Publication owners must be new inputs')
    sources.update(OWNERS)
    predecessor_sources()
    actual = set()
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    require(not path.is_symlink(), 'A production source cannot be a symbolic alias')
                    actual.add(str(path.relative_to(ROOT)))
    require(actual == set(sources), 'Every new production owner requires source admission')
    for name, checksum in sources.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path.read_bytes()) == checksum,
                'An unqualified publication production source changed: ' + name)
    validate_publication_cmake((ROOT / 'teaql_runtime/CMakeLists.txt').read_bytes(), predecessor()['cmake_sha256'])
    return sources
