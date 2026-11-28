"""Admit allocation-domain-preserving request copies after the qualified state transition."""
import base64
import gzip
import json
from pathlib import Path

import m6_request_state_sources as parent
from m6_request_state_sources import require, digest, predecessor_sources, validate_package_cmake
from run_generator_compiler import ROOT, BASE

PREDECESSOR = BASE / 'm6_query_domains_predecessor.json'
PREDECESSOR_SHA256 = '305152791e34f4d0f54b1c03b45f902b1b3d8df93998cec6f02e9db64e798231'
CHANGED = parent.CHANGED
HELPER = '''    Ref<detail::QueryDescription> copy_description() const {
        const auto& source = description();
        auto& user_context = binding_.get();
        if (detail::reference_global(description_.id())) {
            return user_context.make_global<detail::QueryDescription>(source);
        }
        return user_context.make_ref<detail::QueryDescription>(source);
    }

'''


def predecessor():
    data = PREDECESSOR.read_bytes()
    require(digest(data) == PREDECESSOR_SHA256, 'Preserve the exact executed domain predecessor')
    value = json.loads(data)
    checkpoint = BASE / 'm6_request_state_checkpoint.json'
    require(digest(checkpoint.read_bytes()) == value['preceding_checkpoint_sha256']
        and digest(Path(parent.__file__).read_bytes()) == value['preceding_guard_sha256']
        and value['production_sha256'] == json.loads(checkpoint.read_bytes())['production_sha256']
        and value['semantic_acceptance_of_future_changes'] is False,
        'Keep the previous execution and source guard identifiable')
    return value


def expected_runtime():
    value = predecessor()
    data = gzip.decompress(base64.b64decode(value['header_gzip_base64'], validate=True))
    require(digest(data) == value['production_sha256'][CHANGED]
        and data == parent.expected_runtime(), 'The exact preceding runtime header is required')
    text = data.decode()
    before = '''        : binding_(other.binding_),
          description_(binding_.get().make_ref<detail::QueryDescription>(other.description())) {}'''
    require(text.count(before) == 1, 'Require the original request copy constructor')
    text = text.replace(before, '        : binding_(other.binding_), description_(other.copy_description()) {}', 1)
    before = '        auto copy = binding_.get().make_ref<detail::QueryDescription>(description());'
    require(text.count(before) == 2, 'Require both lvalue staging copy paths')
    text = text.replace(before, '        auto copy = copy_description();')
    marker = '    void validate_execution(UserContext& user_context) const {\n'
    require(text.count(marker) == 1, 'Require the exact helper insertion boundary')
    return text.replace(marker, HELPER + marker, 1).encode()


def validate_runtime(data):
    require(type(data) is bytes and data == expected_runtime(),
            'Only the three copy paths and their common allocation-domain helper may change')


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
