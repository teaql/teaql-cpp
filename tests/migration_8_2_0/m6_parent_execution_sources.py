"""Admit a deferred execution owner and one bounded facade replacement."""
import base64
import gzip
import json
from pathlib import Path

import m6_publication_facade_sources as parent
from m6_publication_facade_sources import (predecessor_sources, validate_package_cmake,
    validate_publication_cmake, require, digest, ROOT, BASE)

PREDECESSOR = BASE / 'm6_parent_execution_predecessor.json'
PREDECESSOR_SHA256 = '8da2e5682837cd44e4bd9cf429fa47b8972e415a3980e857f9fe0e80539d1611'
LIVE_PREDECESSOR = BASE / 'm6_live_resolution_predecessor.json'
LIVE_PREDECESSOR_SHA256 = 'fd0ea34f938b7dd9a1a4e0302d6ef8f7448f91beca5e3acda509bb699531ee9e'
ROW_OWNER = 'teaql_runtime/include/teaql/runtime/detail/data_service/entity_query.hpp'
CHANGED = {'teaql_runtime/include/teaql/runtime/entity_query.hpp': '9ae96c5220739439623a5bcd635a9e522227159d9b3039693d30052c825c2f2a', 'teaql_runtime/include/teaql/runtime/detail/data_service/entity_query.hpp': 'cce51cfee7a237d27584b1d9826c4b4e349770d6476e64686ea185f7c0524d11'}
OWNERS = {'teaql_runtime/include/teaql/runtime/detail/query_execution_publication.hpp': 'f10ccf32179d60017f2eeff0a885afb2f501cb6152f045b3e03e41002669436f'}


def predecessor():
    data = PREDECESSOR.read_bytes()
    require(digest(data) == PREDECESSOR_SHA256, 'Preserve the parent execution predecessor')
    value = json.loads(data)
    checkpoint = BASE / 'm6_publication_facade_checkpoint.json'
    expected = parent.predecessor()['production_sha256'].copy()
    expected.update(parent.CHANGED)
    require(digest(checkpoint.read_bytes()) == value['preceding_checkpoint_sha256']
        and digest(Path(parent.__file__).read_bytes()) == value['preceding_guard_sha256']
        and value['production_sha256'] == json.loads(checkpoint.read_bytes())['production_sha256']
        and value['production_sha256'] == expected
        and value['semantic_acceptance_of_future_changes'] is False,
        'Retain the qualified facade state separately from deferred execution acceptance')
    require(set(value['preimages']) == set(CHANGED) - {ROW_OWNER},
            'Preserve the original facade transition separately from row dispatch')
    for name, preimage in value['preimages'].items():
        source = gzip.decompress(base64.b64decode(preimage['gzip_base64'], validate=True))
        require(digest(source) == preimage['sha256'] == expected[name],
                'Preserve the exact preceding facade source')
    live_data = LIVE_PREDECESSOR.read_bytes()
    require(digest(live_data) == LIVE_PREDECESSOR_SHA256, 'Preserve the measured live-resolution predecessor')
    live = json.loads(live_data)
    require(live['semantic_acceptance_of_future_changes'] is False
        and set(live['production_sha256']) == set(expected) | set(OWNERS)
        and live['production_sha256'][ROW_OWNER] == expected[ROW_OWNER]
        and all(live['production_sha256'][name] == checksum
                for name, checksum in expected.items() if name not in value['preimages']),
        'Retain all unrelated production inputs before row enhancement changes')
    for name, preimage in live['preimages'].items():
        source = gzip.decompress(base64.b64decode(preimage['gzip_base64'], validate=True))
        require(digest(source) == preimage['sha256'], 'Preserve every measured source preimage')
        if name in live['production_sha256']:
            require(preimage['sha256'] == live['production_sha256'][name],
                    'Bind source preimages to the measured production state')
    for name, checksum in live['before_evidence_sha256'].items():
        require(digest((parent.ROOT / name).read_bytes()) == checksum, 'Retain the original measured differences')
    return value


def current_sources():
    sources = predecessor()['production_sha256'].copy()
    require(set(CHANGED).issubset(sources) and not set(OWNERS).intersection(sources),
            'Replace only the facade and add only the declared deferred owner')
    sources.update(CHANGED)
    sources.update(OWNERS)
    predecessor_sources()
    actual = set()
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    require(not path.is_symlink(), 'Production owners cannot be symbolic aliases')
                    actual.add(str(path.relative_to(ROOT)))
    require(actual == set(sources), 'Every production owner requires exact source admission')
    for name, checksum in sources.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path.read_bytes()) == checksum,
                'An unqualified parent execution source changed: ' + name)
    validate_publication_cmake((ROOT / 'teaql_runtime/CMakeLists.txt').read_bytes(),
                               parent.parent.predecessor()['cmake_sha256'])
    return sources
