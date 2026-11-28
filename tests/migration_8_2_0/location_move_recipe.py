"""Derive an unchanged-body Core location move from exact predecessor bytes."""
import base64
import gzip
import hashlib
import json

PATHS = ['teaql_runtime/include/teaql/runtime/check_result.hpp', 'teaql_runtime/src/check_result.cpp',
         'teaql_core/include/teaql/core.hpp', 'teaql_core/src/lib.cppm', 'teaql_core/CMakeLists.txt',
         'docs/module_exports.json', 'modules/tests/lookup.cpp', 'modules/tests/teaql_core_lookup.cpp']
NAMES = {'JsonFieldNamingProfile': 'EnumDecl', 'LocationSegment': 'CXXRecordDecl',
         'WireLocationSegment': 'CXXRecordDecl', 'ObjectLocation': 'CXXRecordDecl',
         'json_field_name': 'FunctionDecl', 'json_field_naming_from_model_value': 'FunctionDecl'}
CORE_HEADER = 'teaql_core/include/teaql/core/object_location.hpp'
CORE_SOURCE = 'teaql_core/src/object_location.cpp'


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def between(source, first, following):
    require(source.count(first) == 1 and source.count(following) == 1,
            'Require each complete source boundary exactly once')
    start, end = source.index(first), source.index(following)
    require(start < end, 'The original source boundaries were reordered')
    return source[start:end]


def expected_sources(preimages):
    require(type(preimages) is dict and set(preimages) == set(PATHS),
            'Require every exact original move input')
    original = {}
    for name, value in preimages.items():
        require(type(value) is dict and set(value) == {'sha256', 'gzip_base64'}
                and type(value['sha256']) is str and type(value['gzip_base64']) is str,
                'Require hash-bound source bytes without coercion')
        data = gzip.decompress(base64.b64decode(value['gzip_base64'], validate=True))
        require(digest(data) == value['sha256'], 'A source preimage changed')
        original[name] = data.decode('utf-8')
    result = original.copy()
    header = PATHS[0]
    declarations = between(original[header], 'enum class JsonFieldNamingProfile', 'struct WireCheckResult {')
    result[CORE_HEADER] = ('#pragma once\n#include <teaql/core/value.hpp>\n#include <span>\n\nnamespace teaql {\n'
                           + declarations + '}\n')
    result[header] = original[header].replace(declarations, '', 1).replace(
        '#include <teaql/core/value.hpp>', '#include <teaql/core/value.hpp>\n#include <teaql/core/object_location.hpp>', 1)
    result[header] = result[header].replace('std::string_view debug_name(CheckRule);\nstruct WireCheckResult',
        'std::string_view debug_name(CheckRule);\n\nstruct WireCheckResult', 1)
    source = PATHS[1]
    helpers = between(original[source], 'char32_t next_codepoint(', 'template <class T>\nvoid nullable(')
    name_function = between(original[source], 'String json_field_name(', 'std::string_view wire_id(')
    location_functions = between(original[source], 'Result<JsonFieldNamingProfile, String> json_field_naming_from_model_value(', 'CheckResult::CheckResult(')
    wire_function = between(original[source], 'Json WireLocationSegment::to_json(', 'Json WireCheckResult::to_json(')
    result[CORE_SOURCE] = ('#include <teaql/core/object_location.hpp>\n#include <teaql/core/detail/model_json.hpp>\n'
        '#include <teaql/core/detail/uppercase_tables.hpp>\n#include <algorithm>\n#include <charconv>\n\n'
        'namespace teaql {\nnamespace {\n' + helpers + '}\n\n' + name_function + location_functions + wire_function + '}\n')
    for block in [helpers, name_function, location_functions, wire_function]:
        result[source] = result[source].replace(block, '', 1)
    for line in ['#include <teaql/core/detail/uppercase_tables.hpp>\n', '#include <algorithm>\n', '#include <charconv>\n']:
        require(result[source].count(line) == 1, 'Require the original helper includes')
        result[source] = result[source].replace(line, '', 1)
    core = PATHS[2]
    result[core] = result[core].replace('#include <teaql/core/object_storage.hpp>',
        '#include <teaql/core/object_storage.hpp>\n#include <teaql/core/object_location.hpp>', 1)
    marker = 'namespace teaql::core {\n'
    require(result[core].count(marker) == 1, 'Require the original Core header namespace')
    result[core] = result[core].replace(marker, marker + ''.join('using ::teaql::' + name + ';\n' for name in NAMES), 1)
    module = PATHS[3]
    for namespace in ['teaql', 'teaql::core']:
        marker = 'export namespace ' + namespace + ' {\n'
        require(marker in result[module], 'Require the existing Core module namespace')
        result[module] = result[module].replace(marker, marker + ''.join(
            'using ::' + namespace + '::' + name + ';\n' for name in NAMES), 1)
    cmake = PATHS[4]
    marker = '    src/object_storage.cpp\n'
    require(result[cmake].count(marker) == 1, 'Require the original Core registration')
    result[cmake] = result[cmake].replace(marker, marker + '    src/object_location.cpp\n', 1)
    catalog = PATHS[5]
    ledger = json.loads(original[catalog])
    for namespace in ['teaql', 'teaql::core']:
        for name, kind in NAMES.items():
            require(name not in ledger['packages']['teaql_core'][namespace], 'A moved Core export already exists')
            ledger['packages']['teaql_core'][namespace][name] = dict(kind=kind, header=CORE_HEADER)
    for scopes in ledger['packages'].values():
        for items in scopes.values():
            for name, item in items.items():
                if name in NAMES and item['header'] == header:
                    item['header'] = CORE_HEADER
    result[catalog] = json.dumps(ledger, indent=2) + '\n'
    for path in PATHS[6:]:
        result[path] += '\n' + ''.join('using ::' + namespace + '::' + name + ';\n'
                               for namespace in ['teaql', 'teaql::core'] for name in NAMES)
    return {name: text.encode('utf-8') for name, text in result.items()}
