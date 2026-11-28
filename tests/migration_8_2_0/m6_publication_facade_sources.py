"""Admit the bounded runtime facade transition without relabeling old evidence."""
import base64
import gzip
import json
from pathlib import Path

import m6_publication_sources as parent
from m6_publication_sources import (predecessor_sources, validate_package_cmake,
    validate_publication_cmake, require, digest, ROOT, BASE)

PREDECESSOR = BASE / 'm6_publication_facade_predecessor.json'
PREDECESSOR_SHA256 = 'c3068696d8e10f68c9d23081f620d690083882313e7e15179db08cbeaf587705'
CHANGED = {'teaql_runtime/include/teaql/runtime/entity_query.hpp': 'da1e58e0103df8b1cd1887c6d5777769a65aaf73c32d991f9adfbda90bfaf229', 'teaql_runtime/include/teaql/runtime/detail/query_publication.hpp': '815bee4aa3aae195f69f2e7f5319ce27395eb7a57bbeafc2c502f3a157dfde78', 'teaql_runtime/src/query_publication.cpp': '3ce3004a17bcc4f172a19f0dbc0bb7c6d4ae3cee2e531757f3096d0469c75266', 'teaql_runtime/include/teaql/runtime/detail/query_results.hpp': '17804d0b0323b6a36f9b1c20d0b3bfaf225a8f233164056c673994b60589804b'}


def predecessor():
    data = PREDECESSOR.read_bytes()
    require(digest(data) == PREDECESSOR_SHA256, 'Preserve the executed publication facade predecessor')
    value = json.loads(data)
    checkpoint = BASE / 'm6_publication_owner_checkpoint.json'
    expected = parent.predecessor()['production_sha256'].copy()
    expected.update(parent.OWNERS)
    require(digest(checkpoint.read_bytes()) == value['preceding_checkpoint_sha256']
        and value['production_sha256'] == json.loads(checkpoint.read_bytes())['production_sha256']
        and value['production_sha256'] == expected
        and value['semantic_acceptance_of_future_changes'] is False,
        'Preserve prior source qualification separately from future facade acceptance')
    require(set(value['preimages']) == set(CHANGED), 'Only four existing owners may change')
    for name, preimage in value['preimages'].items():
        source = gzip.decompress(base64.b64decode(preimage['gzip_base64'], validate=True))
        require(digest(source) == preimage['sha256'] == expected[name],
                'Preserve the exact preceding production owner: ' + name)
    return value


def current_sources():
    sources = predecessor()['production_sha256'].copy()
    require(set(CHANGED).issubset(sources), 'Facade integration cannot add a hidden owner')
    sources.update(CHANGED)
    predecessor_sources()
    actual = set()
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    require(not path.is_symlink(), 'A production source cannot be a symbolic alias')
                    actual.add(str(path.relative_to(ROOT)))
    require(actual == set(sources), 'Every production owner requires explicit source admission')
    for name, checksum in sources.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path.read_bytes()) == checksum,
                'An unqualified publication facade source changed: ' + name)
    validate_publication_cmake((ROOT / 'teaql_runtime/CMakeLists.txt').read_bytes(),
                               parent.predecessor()['cmake_sha256'])
    return sources
