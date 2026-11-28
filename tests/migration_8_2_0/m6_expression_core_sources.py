"""Admit Core expression diagnostics separately from the unchanged location move."""
import base64
import gzip
import json
from pathlib import Path

import m6_location_move_sources as parent
from m6_location_move_sources import (ROOT, BASE, require, digest, predecessor_sources,
    validate_package_cmake, validate_publication_cmake, CMAKE_PREDECESSOR_SHA256)

PREDECESSOR = BASE / 'm6_expression_core_predecessor.json'
PREDECESSOR_SHA256 = 'f2b19add16ca86631c4fd4e8a561e62f5eb206be02f96e1417ffb52ca6cecc46'
MOVED = ['teaql_core/include/teaql/core.hpp', 'teaql_core/src/lib.cppm']
ACCEPTANCE = ['docs/module_exports.json', 'modules/tests/lookup.cpp', 'modules/tests/teaql_core_lookup.cpp']
REGISTRATIONS = [*MOVED, 'teaql_core/CMakeLists.txt', *ACCEPTANCE]
OWNERS = {
    'teaql_core/include/teaql/core/eval_location.hpp': '5a1e145a79bec2bdfbd8a0e75a705dfac9298478f9407354e328109a1c43c45a',
    'teaql_core/src/eval_location.cpp': '141545cfaed98665aa4e82d98998927890bc67fad87d14f74cd25f50b98cf351',
}
NAMES = ['ExpressionPath', 'PreloadGuidance', 'WireNotLoadedDiagnostic', 'NotLoadedDiagnostic']


def transition():
    data = PREDECESSOR.read_bytes()
    require(digest(data) == PREDECESSOR_SHA256, 'Preserve the exact Core diagnostic predecessor')
    value = json.loads(data)
    before, previous_outputs = parent.transition()
    expected = before['production_sha256'].copy()
    expected.update({name: digest(previous_outputs[name]) for name in parent.MOVED + parent.ADDED})
    checkpoint = BASE / 'm6_location_move_checkpoint.json'
    require(digest(Path(parent.__file__).read_bytes()) == value['prior_guard_sha256']
        and digest(checkpoint.read_bytes()) == value['prior_checkpoint_sha256']
        and json.loads(checkpoint.read_bytes())['production_sha256'] == expected
        and value['production_sha256'] == expected
        and value['semantic_acceptance_of_future_changes'] is False
        and set(value['preimages']) == set(REGISTRATIONS),
        'Keep the qualified structural move separate from new diagnostic semantics')
    outputs = {}
    for name, preimage in value['preimages'].items():
        source = gzip.decompress(base64.b64decode(preimage['gzip_base64'], validate=True))
        require(digest(source) == preimage['sha256'], 'Preserve each complete registration preimage')
        if name in expected:
            require(digest(source) == expected[name], 'Bind aliases to qualified production headers')
        outputs[name] = source.decode('utf-8')
    header = MOVED[0]
    marker = '#include <teaql/core/object_location.hpp>\n'
    require(outputs[header].count(marker) == 1, 'Require the qualified Core location header')
    outputs[header] = outputs[header].replace(marker, marker + '#include <teaql/core/eval_location.hpp>\n', 1)
    marker = 'namespace teaql::core {\n'
    require(outputs[header].count(marker) == 1, 'Require the Core alias scope')
    outputs[header] = outputs[header].replace(marker, marker + ''.join('using ::teaql::' + n + ';\n' for n in NAMES), 1)
    for scope in ['teaql', 'teaql::core']:
        marker = 'export namespace ' + scope + ' {\n'
        require(marker in outputs[MOVED[1]], 'Require the Core export scope')
        outputs[MOVED[1]] = outputs[MOVED[1]].replace(marker, marker + ''.join(
            'using ::' + scope + '::' + n + ';\n' for n in NAMES), 1)
    cmake = 'teaql_core/CMakeLists.txt'
    marker = '    src/object_location.cpp\n'
    require(outputs[cmake].count(marker) == 1, 'Require the qualified Core implementation owner')
    outputs[cmake] = outputs[cmake].replace(marker, marker + '    src/eval_location.cpp\n', 1)
    catalog = json.loads(outputs[ACCEPTANCE[0]])
    for scope in ['teaql', 'teaql::core']:
        for name in NAMES:
            require(name not in catalog['packages']['teaql_core'][scope], 'Do not replace an export')
            catalog['packages']['teaql_core'][scope][name] = dict(
                kind='CXXRecordDecl', header='teaql_core/include/teaql/core/eval_location.hpp')
    outputs[ACCEPTANCE[0]] = json.dumps(catalog, indent=2) + '\n'
    for name in ACCEPTANCE[1:]:
        outputs[name] += '\n' + ''.join('using ::' + scope + '::' + n + ';\n'
            for scope in ['teaql', 'teaql::core'] for n in NAMES)
    return value, {name: text.encode('utf-8') for name, text in outputs.items()}


def validate_move_acceptance(name, data, old_checksum):
    _, outputs = transition()
    before, _ = parent.transition()
    require(name in ACCEPTANCE and type(data) is bytes
        and old_checksum == before['preimages'][name]['sha256'] and data == outputs[name],
        'Only exact Core diagnostic exports and lookup additions are admitted: ' + name)


def current_sources():
    value, outputs = transition()
    sources = value['production_sha256'].copy()
    sources.update({name: digest(outputs[name]) for name in MOVED})
    require(not set(OWNERS).intersection(sources), 'Add only the two declared Core diagnostic owners')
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
    require(actual == set(sources), 'Every production owner requires exact admission')
    for name, checksum in sources.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path.read_bytes()) == checksum,
                'An unqualified Core diagnostic source changed: ' + name)
    for name, data in outputs.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and path.read_bytes() == data,
                'Only exact Core diagnostic registrations are admitted: ' + name)
    validate_publication_cmake((ROOT / 'teaql_runtime/CMakeLists.txt').read_bytes(), CMAKE_PREDECESSOR_SHA256)
    return sources
