"""Admit checked runtime E results and the exact public export additions."""
import base64
import gzip
import json
from pathlib import Path

import m6_expression_core_sources as parent
from m6_expression_core_sources import (ROOT, BASE, require, digest, predecessor_sources,
    validate_package_cmake, validate_publication_cmake, CMAKE_PREDECESSOR_SHA256)

PREDECESSOR = BASE / 'm6_expression_runtime_predecessor.json'
PREDECESSOR_SHA256 = 'ef7f7c9705f1efdadddda65b7bef6a1afbe174702ce9743445fc3adae1e5f0f1'
HEADER = 'teaql_runtime/include/teaql/runtime/entity_expression.hpp'
PUBLIC_HEADER = 'teaql_runtime/include/teaql/runtime/expression_evaluation.hpp'
CHANGED = {HEADER: '0073ea0f5363fe29a2961884dac71a2cde6cf24c80bef8e69fb5af0f3ad3671e'}
OWNERS = {PUBLIC_HEADER: '93863bd5dfce42430c26a14511fce54f87cd96fccf015d5f7c9ef80676265a16'}
REGISTRATIONS = ['teaql_runtime/include/teaql/runtime.hpp', 'teaql_runtime/src/lib.cppm',
                 'docs/module_exports.json', 'modules/tests/lookup.cpp', 'modules/tests/teaql_runtime_lookup.cpp']
ACCEPTANCE = list(dict.fromkeys([*parent.ACCEPTANCE, *REGISTRATIONS[2:]]))
NAMES = {'ExpressionEvaluation': 'ClassTemplateDecl', 'ExpressionLogicError': 'CXXRecordDecl'}
CALLBACK_PREDECESSOR = BASE / 'm6_expression_runtime_callback_predecessor.json'
CALLBACK_PREDECESSOR_SHA256 = 'ae6266811cb2d50f406412496127156496b250b349a779165fcd43208514c50c'


def transition():
    data = PREDECESSOR.read_bytes()
    require(digest(data) == PREDECESSOR_SHA256, 'Preserve the exact runtime E predecessor')
    value = json.loads(data)
    before, previous_outputs = parent.transition()
    expected = before['production_sha256'].copy()
    expected.update({name: digest(previous_outputs[name]) for name in parent.MOVED})
    expected.update(parent.OWNERS)
    checkpoint = BASE / 'm6_expression_core_checkpoint.json'
    require(digest(Path(parent.__file__).read_bytes()) == value['prior_guard_sha256']
        and digest(checkpoint.read_bytes()) == value['prior_checkpoint_sha256']
        and json.loads(checkpoint.read_bytes())['production_sha256'] == expected
        and value['production_sha256'] == expected
        and value['semantic_acceptance_of_future_changes'] is False
        and set(value['preimages']) == {HEADER, *REGISTRATIONS},
        'Preserve qualified Core diagnostics separately from runtime integration')
    original = {}
    for name, preimage in value['preimages'].items():
        source = gzip.decompress(base64.b64decode(preimage['gzip_base64'], validate=True))
        require(digest(source) == preimage['sha256'], 'Preserve every complete runtime preimage')
        if name in expected:
            require(digest(source) == expected[name], 'Bind old runtime owners to their qualified state')
        original[name] = source
    outputs = {}
    marker = b'#include <teaql/runtime/entity_expression.hpp>\n'
    require(original[REGISTRATIONS[0]].count(marker) == 1, 'Require the existing Runtime header entry')
    outputs[REGISTRATIONS[0]] = original[REGISTRATIONS[0]].replace(marker,
        marker + ('#include <' + PUBLIC_HEADER.split('/include/')[1] + '>\n').encode(), 1)
    marker = b'using ::teaql::RuntimeExpression;\n'
    require(original[REGISTRATIONS[1]].count(marker) == 1, 'Require the existing Runtime module entry')
    outputs[REGISTRATIONS[1]] = original[REGISTRATIONS[1]].replace(marker,
        marker + ''.join('using ::teaql::' + n + ';\n' for n in NAMES).encode(), 1)
    catalog = json.loads(original[REGISTRATIONS[2]])
    for name, kind in NAMES.items():
        require(name not in catalog['packages']['teaql_runtime']['teaql'], 'Do not replace an export')
        catalog['packages']['teaql_runtime']['teaql'][name] = dict(kind=kind, header=PUBLIC_HEADER)
    outputs[REGISTRATIONS[2]] = (json.dumps(catalog, indent=2) + '\n').encode()
    for name in REGISTRATIONS[3:]:
        # The combined lookup intentionally covers only Memory/Async/Core.
        outputs[name] = original[name] if name == 'modules/tests/lookup.cpp' else (
            original[name] + ('\n' + ''.join('using ::teaql::' + n + ';\n' for n in NAMES)).encode())
    callback_data = CALLBACK_PREDECESSOR.read_bytes()
    require(digest(callback_data) == CALLBACK_PREDECESSOR_SHA256,
            'Preserve the measured callback teardown predecessor')
    callback = json.loads(callback_data)
    require(callback['semantic_acceptance_of_future_changes'] is False
        and set(callback['preimages']) == {HEADER, PUBLIC_HEADER}
        and digest((BASE / 'm6_expression_runtime_callback_before.json').read_bytes()) == callback['before_probe_sha256'],
        'Retain the complete instrumented before-repair evidence')
    intermediate = expected.copy()
    intermediate.update({name: digest(source) for name, source in outputs.items() if name in expected})
    for name, preimage in callback['preimages'].items():
        source = gzip.decompress(base64.b64decode(preimage['gzip_base64'], validate=True))
        require(digest(source) == preimage['sha256'], 'Retain every complete measured callback owner')
        intermediate[name] = digest(source)
    require(callback['production_sha256'] == intermediate,
            'The callback repair must preserve every unrelated measured owner')
    return value, outputs, original


def validate_move_acceptance(name, data, old_checksum):
    value, outputs, original = transition()
    if name not in outputs:
        parent.validate_move_acceptance(name, data, old_checksum)
        return
    require(name in ACCEPTANCE and type(data) is bytes and data == outputs[name],
            'Only the exact runtime result/exception exports are admitted: ' + name)
    if name in parent.ACCEPTANCE:
        parent.validate_move_acceptance(name, original[name], old_checksum)
    else:
        require(old_checksum == value['preimages'][name]['sha256'],
                'Bind the unchanged preceding Runtime lookup to its original manifest')


def current_sources():
    value, outputs, _ = transition()
    sources = value['production_sha256'].copy()
    sources.update(CHANGED)
    require(not set(OWNERS).intersection(sources), 'Add only the declared result/exception owner')
    sources.update(OWNERS)
    sources.update({name: digest(data) for name, data in outputs.items() if name in sources})
    predecessor_sources()
    actual = set()
    for package in ['teaql_memory', 'teaql_async', 'teaql_core', 'teaql_data_service',
                    'teaql_sql', 'teaql_runtime', 'teaql_provider_sqlite']:
        for directory in ['include', 'src']:
            for path in (ROOT / package / directory).rglob('*'):
                if path.is_file() and path.suffix in ['.cpp', '.hpp', '.cppm']:
                    require(not path.is_symlink(), 'Production owners cannot be symbolic aliases')
                    actual.add(str(path.relative_to(ROOT)))
    require(actual == set(sources), 'Every runtime production owner requires exact admission')
    for name, checksum in sources.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path.read_bytes()) == checksum,
                'An unqualified runtime E source changed: ' + name)
    _, previous_outputs = parent.transition()
    registrations = {**previous_outputs, **outputs}
    for name, data in registrations.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and path.read_bytes() == data,
                'Only exact current Core/Runtime registrations are admitted: ' + name)
    validate_publication_cmake((ROOT / 'teaql_runtime/CMakeLists.txt').read_bytes(), CMAKE_PREDECESSOR_SHA256)
    return sources
