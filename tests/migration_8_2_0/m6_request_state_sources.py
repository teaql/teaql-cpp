"""Admit the exact current request-state transition without relabeling its predecessor."""
import base64
import gzip
import hashlib
import json
from pathlib import Path

from run_generator_compiler import ROOT, BASE

PREDECESSOR = BASE / 'm6_request_state_runtime_predecessor.json'
PREDECESSOR_SHA256 = 'da26ad9317e501888840fce25c0ebed8cc49bc5da745c2dd8c62d57cbd6c8551'
CHANGED = 'teaql_runtime/include/teaql/runtime/entity_query.hpp'
ADDITIONAL = {'teaql_core/include/teaql/core/request_matching.hpp',
              'teaql_runtime/include/teaql/runtime/generated_query_matching.hpp'}
TRANSFORMS = [
    ('''    // The source's consuming method returns only its core query. This differs
    // from QuerySelection::into_query(), which applies options and enhancements.
    SelectQuery intoQuery() &&
        requires(!Purposed)
    {
        auto result = coreQuery();
''', '''    // Current generated conversion applies the complete selection. coreQuery()
    // remains the explicit bare snapshot; conversion consumes this wrapper.
    SelectQuery intoQuery() &&
        requires(!Purposed)
    {
        auto captured = selection();
        auto result = std::move(captured).into_query();
'''),
    ('''        auto query = child.query.clone(r);
        query.purpose_text.reset();
''', '''        request::QuerySelection captured(std::allocator_arg, Allocator(r), child);
        auto query = std::move(captured).into_query();
        query.purpose_text.reset();
''')]


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def predecessor():
    data = PREDECESSOR.read_bytes()
    require(digest(data) == PREDECESSOR_SHA256, 'Preserve the exact qualified predecessor')
    value = json.loads(data)
    require(len(value['production_sha256']) == 481
        and value['semantic_acceptance_of_future_changes'] is False,
        'Source identity is not semantic acceptance')
    return value


def predecessor_sources():
    value = predecessor()
    pins = BASE / 'historical_query_current_binding_inputs.json'
    require(digest(pins.read_bytes()) == value['historical_binding_manifest_sha256'],
            'Preserve the historical binding manifest')
    sources = {name: checksum for name, checksum in value['production_sha256'].items()
               if name not in ADDITIONAL}
    require(sources == json.loads(pins.read_bytes())['production_sha256'],
            'The transition must retain every predecessor source identity')
    return sources


def expected_runtime():
    value = predecessor()
    saved = value['preimages'][CHANGED]
    data = gzip.decompress(base64.b64decode(saved['gzip_base64'], validate=True))
    require(digest(data) == saved['sha256'] == value['production_sha256'][CHANGED],
            'The complete preceding runtime header is required')
    text = data.decode()
    for before, after in TRANSFORMS:
        require(text.count(before) == 1, 'Require the exact source contract before replacement')
        text = text.replace(before, after, 1)
    return text.encode()


def validate_runtime(data):
    require(type(data) is bytes and data == expected_runtime(),
            'Only complete selection conversion and relation-filter capture may change')


def validate_package_cmake(data, preceding_checksum):
    require(type(data) is bytes, 'The package declaration must retain its source bytes')
    text = data.decode()
    version = 'project(teaql_cpp VERSION 0.2.0 LANGUAGES CXX)'
    declaration = '''    set_target_properties(${target} PROPERTIES
        INTERFACE_TEAQL_CPP_VERSION "${PROJECT_VERSION}")
    set_property(TARGET ${target} APPEND PROPERTY COMPATIBLE_INTERFACE_STRING TEAQL_CPP_VERSION)
'''
    require(text.count(version) == 1 and text.count(declaration) == 1,
            'Keep the already-qualified candidate version and exported package identity')
    preceding = text.replace(version, 'project(teaql_cpp VERSION 0.1.0 LANGUAGES CXX)', 1)
    preceding = preceding.replace(declaration, '', 1)
    require(digest(preceding.encode()) == preceding_checksum,
            'Only the qualified M6 library version and identity declarations may change')


def current_sources():
    sources = predecessor()['production_sha256'].copy()
    predecessor_sources()
    actual = set()
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    require(not path.is_symlink(), 'A production source cannot be a symbolic alias')
                    actual.add(str(path.relative_to(ROOT)))
    require(actual == set(sources), 'A new production owner requires an explicit source transition')
    for name, checksum in sources.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink(), 'A production source is missing or aliased')
        data = path.read_bytes()
        if name == CHANGED:
            validate_runtime(data)
            sources[name] = digest(data)
        else:
            require(digest(data) == checksum, 'An unrelated production source changed: ' + name)
    return sources
