"""Validate bounded historical inherited routes before exposing predecessor views."""
import copy
import gzip
import hashlib

import historical_inherited_business_admission as admission
from historical_mutation_values_registration import row_normalizer
from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from stream_capture_decision_contract import same

PREDECESSOR = BASE / 'm7_historical_inherited_routing_predecessor.json'
PREDECESSOR_SHA256 = 'eae7f09d787263465a1072b8ddd7af42a507ad5c6acfde2554446512f1876adc'
PROGRAM = ROOT / 'tests/migration_8_2_0/historical_inherited_business_admission.py'
LABELS = {'historical_5_0_6', 'historical_native64', 'inherited_business_ids'}
TRANSFORMS = {
    'cmake/historical_query.cmake': [
        ('    include(${PROJECT_BINARY_DIR}/historical_query_roles.cmake)',
         '''    include(${PROJECT_BINARY_DIR}/historical_query_roles.cmake)
    execute_process(COMMAND ${Python3_EXECUTABLE} -B
        ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_inherited_business_routing.py --emit-cmake
        OUTPUT_FILE ${PROJECT_BINARY_DIR}/historical_inherited_business_roles.cmake
        COMMAND_ERROR_IS_FATAL ANY)
    include(${PROJECT_BINARY_DIR}/historical_inherited_business_roles.cmake)'''),
        ('        set(name ${ARGV1})\n        if(name STREQUAL "sql_query_rust_parity"',
         '''        set(name ${ARGV1})
        if(name IN_LIST teaql_inherited_native_tests OR name IN_LIST teaql_inherited_module_tests)
            set(inherited_profile native)
            if(name IN_LIST teaql_inherited_module_tests)
                set(inherited_profile modules_native)
            endif()
            add_test(NAME ${name} COMMAND ${Python3_EXECUTABLE} -B
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_inherited_business_admission.py
                --profile ${inherited_profile} --check-test ${name})
            set_property(GLOBAL APPEND PROPERTY TEAQL_INHERITED_BUSINESS_RECEIPT_TESTS
                "${name}|${CMAKE_CURRENT_SOURCE_DIR}")
            return()
        endif()
        if(name STREQUAL "sql_query_rust_parity"'''),
        ('function(teaql_finalize_historical_query)\n    get_property(sql_query_rows',
         '''function(teaql_finalize_historical_query)
    get_property(inherited_rows GLOBAL PROPERTY TEAQL_INHERITED_BUSINESS_RECEIPT_TESTS)
    foreach(row IN LISTS inherited_rows)
        string(REPLACE "|" ";" entry "${row}")
        list(GET entry 0 name)
        list(GET entry 1 directory)
        set_property(TEST ${name} DIRECTORY ${directory} APPEND PROPERTY LABELS
            historical_5_0_6 historical_native64 inherited_business_ids)
    endforeach()
    get_property(sql_query_rows'''),
    ],
    'tests/migration_8_2_0/historical_query_active_routing.py': [
        ('    from historical_sql_query_routing import restore_parent_inventory as restore_sql_query_parent\n'
         '    document = restore_sql_query_parent(document, build, profile)',
         '    from historical_inherited_business_routing import restore_parent_inventory as restore_inherited_parent\n'
         '    document = restore_inherited_parent(document, build, profile)\n'
         '    from historical_sql_query_routing import restore_parent_inventory as restore_sql_query_parent\n'
         '    document = restore_sql_query_parent(document, build, profile)'),
    ],
    'tests/migration_8_2_0/historical_sql_query_routing.py': [
        ('def validate_source_transition(name, body, prior_checksum):\n    value = predecessor()',
         'def validate_source_transition(name, body, prior_checksum):\n'
         '    from historical_inherited_business_routing import restore_source\n'
         '    body = restore_source(name, body)\n    value = predecessor()'),
    ],
}


def predecessor():
    require(digest(PREDECESSOR) == PREDECESSOR_SHA256, 'Preserve exact preceding routing sources and registries')
    value = strict_json(PREDECESSOR.read_text())
    require(value.get('schema') == 'teaql.cpp.m7.historical_inherited_routing_predecessor.v1'
            and set(value.get('files', {})) == set(TRANSFORMS)
            and value.get('active_routing_changed') is False and value.get('whole_goal_complete') is False,
            'Only three explicit routing owners may change')
    return value


def expected_source(name):
    value = predecessor()
    require(name in TRANSFORMS, 'Unrelated sources cannot use the inherited routing transition')
    row = value['files'][name]
    require(hashlib.sha256(row['source'].encode()).hexdigest() == row['sha256'], 'Preserve complete preimages')
    source = row['source']
    for before, after in TRANSFORMS[name]:
        count = 2 if name.endswith('historical_query_active_routing.py') else 1
        require(source.count(before) == count, 'Keep every preceding routing function and all exact anchors')
        source = source.replace(before, after)
    return source.encode()


def restore_source(name, body):
    from current_comparison_bindings import restore_routing_source
    body = restore_routing_source(name, body)
    if name not in TRANSFORMS:
        return body
    require(type(body) is bytes and body == expected_source(name),
            'Only exact inherited receipt routing additions may change this source: ' + name)
    return predecessor()['files'][name]['source'].encode()


def validate_sources():
    for name in TRANSFORMS:
        restore_source(name, (ROOT / name).read_bytes())


def parent_inventory(profile):
    require(profile in ['native', 'modules_native'], 'Select an explicit current frontend')
    row = predecessor()['inventories'][profile]
    path = ROOT / row['path']
    require(digest(path) == row['sha256'], 'Preserve the complete preceding test registry')
    return strict_json(gzip.decompress(path.read_bytes()).decode())


def rows(document):
    require(type(document) is dict and type(document.get('tests')) is list, 'Use a complete actual registry')
    result = {}
    for row in document['tests']:
        require(type(row) is dict and type(row.get('name')) is str and row['name'] not in result,
                'Test registrations need unique names')
        result[row['name']] = row
    return result


def names(profile):
    require(profile in ['native', 'modules_native'], 'Select an explicit current frontend')
    return admission.selected_names('native') + (
        admission.selected_names('modules_native') if profile == 'modules_native' else [])


def expected_row(before):
    name = before['name']
    profile = 'modules_native' if name.startswith('module_') else 'native'
    require(name in admission.selected_names(profile), 'A current or unexecuted check cannot become historical')
    result = copy.deepcopy(before)
    result['command'] = [before['command'][0], '-B', str(PROGRAM), '--profile', profile, '--check-test', name]
    props = {row['name']: row['value'] for row in result.get('properties', [])}
    props['LABELS'] = sorted(set(props.get('LABELS', [])) | LABELS)
    result['properties'] = [{'name': key, 'value': value} for key, value in sorted(props.items())]
    return result


def restore_parent_inventory(document, build, profile):
    from current_comparison_bindings import restore_join_inventory
    document = restore_join_inventory(document, build, profile)
    before, actual = rows(parent_inventory(profile)), rows(document)
    selected = set(names(profile))
    require(set(actual) == set(before), 'Keep every preceding test and reject unqualified new callers')
    python = before[next(iter(selected))]['command'][0]
    normalize = row_normalizer(build, python)
    output = copy.deepcopy(document)
    restored = rows(output)
    for name in selected:
        require(same(normalize(actual[name]), normalize(expected_row(before[name]))),
                'An inherited route changed its exact command, labels or preceding obligations: ' + name)
        restored[name].clear()
        restored[name].update(copy.deepcopy(before[name]))
    callers = {name for name, row in actual.items() if str(PROGRAM) in row.get('command', [])}
    require(callers == selected and admission.CURRENT_MODULE_GUARD not in selected,
            'Only qualified historical checks may consume inherited receipts')
    for name in set(before) - selected:
        wanted, current = normalize(before[name]), normalize(actual[name])
        if 'command' not in wanted:
            current.pop('command', None)
        require(same(wanted, current), 'An unrelated/current registration changed: ' + name)
    return output


def emit_cmake():
    for variable, profile in [('teaql_inherited_native_tests', 'native'),
                               ('teaql_inherited_module_tests', 'modules_native')]:
        selected = admission.selected_names(profile)
        require(all(name.replace('_', '').isalnum() for name in selected), 'Only literal project test names enter CMake')
        print('set(' + variable + '\n    ' + '\n    '.join(selected) + '\n)')


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--emit-cmake', action='store_true', required=True)
    parser.parse_args()
    emit_cmake()
