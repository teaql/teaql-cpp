"""Validate the exact supplementary SQL-query route before restoring old views."""
import copy
import gzip
import hashlib
from pathlib import Path

from historical_query_inputs import ROOT, BASE, require, strict_json, digest

PREDECESSOR = BASE / 'historical_sql_query_routing_predecessor.json'
PREDECESSOR_SHA256 = '6fdc2be099f0af1ea48c08188a03262049d7ac83331706ebe565bbf58d062d99'
LABELS = ['historical_5_0_6', 'historical_native64', 'sql_query_observer']
TRANSFORMS = {
    'cmake/historical_query.cmake': [
        ('        set(name ${ARGV1})\n        if(name IN_LIST teaql_query_historical_tests)',
         '''        set(name ${ARGV1})
        if(name STREQUAL "sql_query_rust_parity" OR name STREQUAL "module_sql_query_rust_parity")
            set(sql_query_profile native)
            if(name STREQUAL "module_sql_query_rust_parity")
                set(sql_query_profile modules_native)
            endif()
            add_test(NAME ${name} COMMAND ${Python3_EXECUTABLE} -B
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/historical_sql_query_admission.py
                --profile ${sql_query_profile} --check-test ${name})
            set_property(GLOBAL APPEND PROPERTY TEAQL_SQL_QUERY_RECEIPT_TESTS
                "${name}|${CMAKE_CURRENT_SOURCE_DIR}")
            return()
        endif()
        if(name IN_LIST teaql_query_historical_tests)'''),
        ('function(teaql_finalize_historical_query)\n    get_property(rows GLOBAL PROPERTY TEAQL_QUERY_RECEIPT_TESTS)',
         '''function(teaql_finalize_historical_query)
    get_property(sql_query_rows GLOBAL PROPERTY TEAQL_SQL_QUERY_RECEIPT_TESTS)
    foreach(row IN LISTS sql_query_rows)
        string(REPLACE "|" ";" entry "${row}")
        list(GET entry 0 name)
        list(GET entry 1 directory)
        set_property(TEST ${name} DIRECTORY ${directory} APPEND PROPERTY LABELS
            historical_5_0_6 historical_native64 sql_query_observer)
    endforeach()
    get_property(rows GLOBAL PROPERTY TEAQL_QUERY_RECEIPT_TESTS)'''),
    ],
    'tests/migration_8_2_0/historical_query_active_routing.py': [
        ('def validate_registration(document, build, profile):\n    value = profile_spec(profile)',
         '''def validate_registration(document, build, profile):
    from historical_sql_query_routing import restore_parent_inventory as restore_sql_query_parent
    document = restore_sql_query_parent(document, build, profile)
    value = profile_spec(profile)'''),
        ('''    validate_registration(document, build, profile)
    parent = inventory(parent_inventory(profile))''',
         '''    validate_registration(document, build, profile)
    from historical_sql_query_routing import restore_parent_inventory as restore_sql_query_parent
    document = restore_sql_query_parent(document, build, profile)
    parent = inventory(parent_inventory(profile))'''),
    ],
    'tests/migration_8_2_0/historical_query_current_bindings.py': [
        ('from module_factory_sources import current_sources, predecessor_sources, validate_package_cmake, validate_publication_cmake, validate_move_acceptance, ACCEPTANCE',
         '''from module_factory_sources import predecessor_sources, validate_package_cmake, validate_publication_cmake, validate_move_acceptance, ACCEPTANCE
from query_metadata_observer_sources import current_sources
from historical_sql_query_routing import TRANSFORMS, validate_source_transition, validate_acceptance_transition'''),
        ("        if name == 'CMakeLists.txt':", '''        if name in TRANSFORMS:
            validate_source_transition(name, path.read_bytes(), checksum)
            data['acceptance_sha256'][name] = digest(path)
        elif name == 'CMakeLists.txt':'''),
        ('            validate_move_acceptance(name, path.read_bytes(), checksum)',
         '            validate_acceptance_transition(name, path.read_bytes(), checksum)'),
    ],
}


def predecessor():
    require(digest(PREDECESSOR) == PREDECESSOR_SHA256, 'Preserve the complete preceding routing sources')
    value = strict_json(PREDECESSOR.read_text())
    require(value['schema'] == 'teaql.cpp.historical_sql_query_routing_predecessor.v1'
        and value['whole_goal_complete'] is False and set(value['files']) == set(TRANSFORMS),
        'The exact three supplementary routing owners are required')
    return value


def expected_source(name):
    value = predecessor()
    require(name in TRANSFORMS, 'An unrelated source cannot use this transition')
    image = value['files'][name]
    text = image['source']
    require(hashlib.sha256(text.encode()).hexdigest() == image['sha256'], 'The exact source preimage is required')
    for before, after in TRANSFORMS[name]:
        require(text.count(before) == 1, 'The supplementary route must preserve every preceding source body')
        text = text.replace(before, after, 1)
    return text.encode()


def validate_source_transition(name, body, prior_checksum):
    from historical_inherited_business_routing import restore_source
    body = restore_source(name, body)
    value = predecessor()
    require(type(body) is bytes and prior_checksum == value['files'][name]['sha256']
        and body == expected_source(name), 'Only the exact supplementary SQL-query route is admitted: ' + name)


def validate_acceptance_transition(name, body, prior_checksum):
    """Replay qualified M6 export transitions back to the retained binding owner."""
    import sample_info_sources as info
    from module_factory_sources import validate_move_acceptance
    from build_declaration_sources import restore_source
    body = restore_source(name, body)
    if name in info.ADDITIONAL:
        _, additional = info.expected_sources()
        require(type(body) is bytes and hashlib.sha256(body).hexdigest() == additional[name],
                'Keep the qualified sample Info exports exact')
        value = strict_json(info.PREDECESSOR.read_text())
        image = value['files'][name]
        body = image['source'].encode()
        require(hashlib.sha256(body).hexdigest() == image['sha256'],
                'Keep the exact export predecessor before the Info extension')
    validate_move_acceptance(name, body, prior_checksum)


def rows(document):
    require(type(document) is dict and type(document.get('tests')) is list, 'A complete test registry is required')
    result = {}
    for row in document['tests']:
        require(type(row) is dict and type(row.get('name')) is str and row['name'] not in result,
                'Every test registration must have a unique name')
        result[row['name']] = row
    return result


def restore_parent_inventory(document, build, profile):
    require(profile in ['native', 'modules_native'], 'Use an explicit current frontend')
    image = predecessor()['inventories'][profile]
    path = ROOT / image['path']
    require(digest(path) == image['sha256'], 'Preserve the complete preceding registry')
    parent = rows(strict_json(gzip.decompress(path.read_bytes()).decode()))
    actual = rows(document)
    names = ['sql_query_rust_parity'] + (['module_sql_query_rust_parity'] if profile == 'modules_native' else [])
    from historical_mutation_values_registration import row_normalizer
    normalize = row_normalizer(build, parent[names[0]]['command'][0])
    result = copy.deepcopy(document)
    output = rows(result)
    for name in names:
        require(name in actual and name in parent, 'Keep every original SQL-query comparison')
        expected = copy.deepcopy(parent[name])
        route_profile = 'modules_native' if name.startswith('module_') else 'native'
        expected['command'] = [parent[name]['command'][0], '-B',
            str(ROOT / 'tests/migration_8_2_0/historical_sql_query_admission.py'),
            '--profile', route_profile, '--check-test', name]
        properties = {entry['name']: entry['value'] for entry in expected.get('properties', [])}
        properties['LABELS'] = sorted(set(properties.get('LABELS', [])) | set(LABELS))
        expected['properties'] = [{'name': key, 'value': value} for key, value in sorted(properties.items())]
        require(normalize(actual[name]) == normalize(expected),
                'The historical SQL-query route changed its command or preceding responsibilities: ' + name)
        output[name].clear()
        output[name].update(copy.deepcopy(parent[name]))
    return result
