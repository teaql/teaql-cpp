"""Admit only outer-only Core list preparation after the qualified query owners."""
import base64
import gzip
import json
from pathlib import Path

import m6_parent_execution_sources as parent
from m6_parent_execution_sources import (predecessor_sources, validate_package_cmake,
    validate_publication_cmake, require, digest, ROOT, BASE)

PREDECESSOR = BASE / 'm6_generated_views_limit_predecessor.json'
PREDECESSOR_SHA256 = '45c5fbb030da26c3ded9bc98e3f5a592b185e8e934da080f7f4f60b528b6f82d'
CHANGED = {'teaql_core/src/query.cpp': '56b01a43092a544e103fe57af273e1e3126b633181c0328ff135ac7aa1dd0197'}
OWNERS = {}
CMAKE_PREDECESSOR_SHA256 = parent.parent.parent.predecessor()['cmake_sha256']


def predecessor():
    data = PREDECESSOR.read_bytes()
    require(digest(data) == PREDECESSOR_SHA256, 'Preserve the measured list-preparation predecessor')
    value = json.loads(data)
    expected = parent.predecessor()['production_sha256'].copy()
    expected.update(parent.CHANGED)
    expected.update(parent.OWNERS)
    checkpoint = BASE / 'm6_parent_execution_checkpoint.json'
    require(digest(Path(parent.__file__).read_bytes()) == value['parent_guard_sha256']
        and digest(checkpoint.read_bytes()) == value['parent_checkpoint_sha256']
        and json.loads(checkpoint.read_bytes())['production_sha256'] == expected
        and value['production_sha256'] == expected
        and value['semantic_acceptance_of_future_changes'] is False
        and set(value['preimages']) == set(CHANGED),
        'Keep the preceding 484-input runtime qualification separate from this source transition')
    removed = b'''    for (auto& relation : relations) {
        if (relation.query) {
            relation.query->apply_list_limit(10'000);
        }
    }
    for (auto& child : child_enhancements) {
        child.apply_list_limit(10'000);
    }
'''
    for name, preimage in value['preimages'].items():
        before = gzip.decompress(base64.b64decode(preimage['gzip_base64'], validate=True))
        require(digest(before) == preimage['sha256'] == expected[name]
            and before.count(removed) == 1
            and digest(before.replace(removed, b'', 1)) == CHANGED[name],
            'Only the two recursive list-limit loops may change in the complete Core owner')
    for name, checksum in value['before_evidence_sha256'].items():
        require(digest((parent.ROOT / name).read_bytes()) == checksum,
                'Retain the complete measured original/current SQLite differences')
    return value


def current_sources():
    sources = predecessor()['production_sha256'].copy()
    sources.update(CHANGED)
    predecessor_sources()
    actual = set()
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    require(not path.is_symlink(), 'A production owner cannot be a symbolic alias')
                    actual.add(str(path.relative_to(ROOT)))
    require(actual == set(sources), 'Every production owner requires exact source admission')
    for name, checksum in sources.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path.read_bytes()) == checksum,
                'An unqualified generated-view production source changed: ' + name)
    validate_publication_cmake((ROOT / 'teaql_runtime/CMakeLists.txt').read_bytes(),
                               CMAKE_PREDECESSOR_SHA256)
    return sources
