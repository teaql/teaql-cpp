"""Admit only the default-path constructor adapter after qualified runtime E."""
import base64
import gzip
import json
from pathlib import Path

import m6_expression_runtime_sources as parent
from m6_expression_runtime_sources import (ROOT, BASE, require, digest, predecessor_sources,
    validate_package_cmake, validate_publication_cmake, validate_move_acceptance, ACCEPTANCE,
    CMAKE_PREDECESSOR_SHA256)

PREDECESSOR = BASE / 'm6_generated_expression_predecessor.json'
PREDECESSOR_SHA256 = '024f767d1130f177f895990d8617975cb8ca4ce0d6d821aebd92b09dc24e3e43'
HEADER = parent.HEADER
HELPER = b'''    RuntimeExpression with_default_path(JsonFieldNamingProfile profile) const {
        (void)result();
        if (path_) {
            return *this;
        }
        return with_path(ExpressionPath(std::allocator_arg, Allocator(memory_resource())), profile);
    }

'''


def expected_sources():
    data = PREDECESSOR.read_bytes()
    require(digest(data) == PREDECESSOR_SHA256, 'Preserve the generated-E constructor predecessor')
    value = json.loads(data)
    previous, outputs, _ = parent.transition()
    expected = previous['production_sha256'].copy()
    expected.update(parent.CHANGED)
    expected.update(parent.OWNERS)
    expected.update({name: digest(body) for name, body in outputs.items() if name in expected})
    checkpoint = BASE / 'm6_expression_runtime_checkpoint.json'
    require(digest(Path(parent.__file__).read_bytes()) == value['prior_guard_sha256']
        and digest(checkpoint.read_bytes()) == value['prior_checkpoint_sha256']
        and json.loads(checkpoint.read_bytes())['production_sha256'] == expected
        and value['production_sha256'] == expected
        and value['semantic_acceptance_of_future_changes'] is False
        and set(value['preimages']) == {HEADER},
        'Preserve the complete qualified runtime state before the constructor adapter')
    preimage = value['preimages'][HEADER]
    before = gzip.decompress(base64.b64decode(preimage['gzip_base64'], validate=True))
    marker = b'    RuntimeExpression with_path(ExpressionPath path, JsonFieldNamingProfile profile) const {\n'
    require(digest(before) == preimage['sha256'] == expected[HEADER]
        and before.count(marker) == 1 and HELPER not in before,
        'Require the complete exact preimage and a single constructor insertion')
    body = before.replace(marker, HELPER + marker, 1)
    expected[HEADER] = digest(body)
    return expected, body


def current_sources():
    sources, body = expected_sources()
    predecessor_sources()
    actual = set()
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    require(not path.is_symlink(), 'A production owner cannot be a symbolic alias')
                    actual.add(str(path.relative_to(ROOT)))
    require(actual == set(sources), 'Do not add an unqualified expression owner')
    for name, checksum in sources.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path.read_bytes()) == checksum,
                'An unqualified generated-E runtime source changed: ' + name)
    require((ROOT / HEADER).read_bytes() == body, 'Only the default-path adapter may change')
    _, outputs, _ = parent.transition()
    _, earlier = parent.parent.transition()
    for name, data in {**earlier, **outputs}.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and path.read_bytes() == data,
                'Preserve qualified Core/Runtime registrations: ' + name)
    validate_publication_cmake((ROOT / 'teaql_runtime/CMakeLists.txt').read_bytes(), CMAKE_PREDECESSOR_SHA256)
    return sources
