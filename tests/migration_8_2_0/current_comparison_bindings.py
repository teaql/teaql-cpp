"""Join current and historical comparison registrations without mixing source epochs."""
import argparse
import copy
import gzip
import hashlib
import json
from pathlib import Path
import subprocess

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_query_complete_routing_preparation import inventory, properties
from historical_mutation_values_registration import row_normalizer
from stream_capture_decision_contract import same

PREDECESSOR = BASE / 'm7_current_comparison_binding_predecessor.json'
PREDECESSOR_SHA256 = '029a2d282c1cea73aeebe01b70875b5063bb8a574313ed2d1167f297f64c56fa'
PROGRAM = ROOT / 'tests/migration_8_2_0/current_comparison_bindings.py'
JOINS = {'parity_custom_comparison_binding_join': 'custom',
         'parity_paired_source_binding_join': 'paired'}
LABELS = {'current_source_binding_8_2_0', 'versioned_comparison_join'}
MANIFEST = 'docs/parity/custom_comparison_binding_manifest_5_0_6.json.gz'
PAIRED = 'docs/parity/current_registered_bindings_paired_optimized_5_0_6.json.gz'
NARROW_INITIAL = 'docs/parity/current_narrow_source_registration_initial_5_0_6.json.gz'
NARROW_CORPUS = 'tests/parity/narrow_integer_codec_5_0_6_cases.json.gz'
NARROW_EXECUTION = 'docs/parity/narrow_integer_codec_current_5_0_6.json.gz'
KEYWORDS = str((BASE / 'm7_option_keyword_rules_final.json').relative_to(ROOT))


def predecessor():
    require(digest(PREDECESSOR) == PREDECESSOR_SHA256, 'Keep the complete preceding join/source epochs')
    value = strict_json(PREDECESSOR.read_text())
    require(value['schema'] == 'teaql.cpp.m7.current_comparison_binding_predecessor.v1'
            and value['active_routing_changed'] is False and value['whole_goal_complete'] is False,
            'The preceding binding frame cannot claim future activation or completion')
    return value


def expected_routing_source():
    source = predecessor()['files']['cmake/historical_query.cmake']['source']
    anchor = '        if(name IN_LIST teaql_inherited_native_tests OR name IN_LIST teaql_inherited_module_tests)'
    insertion = '''        if(name STREQUAL "parity_custom_comparison_binding_join" OR
           name STREQUAL "parity_paired_source_binding_join")
            set(binding_join custom)
            if(name STREQUAL "parity_paired_source_binding_join")
                set(binding_join paired)
            endif()
            add_test(NAME ${name} COMMAND ${Python3_EXECUTABLE} -B
                ${PROJECT_SOURCE_DIR}/tests/migration_8_2_0/current_comparison_bindings.py
                --profile ${teaql_query_profile} --join ${binding_join})
            set_property(GLOBAL APPEND PROPERTY TEAQL_CURRENT_BINDING_JOIN_TESTS
                "${name}|${CMAKE_CURRENT_SOURCE_DIR}")
            return()
        endif()
'''
    require(source.count(anchor) == 1, 'Preserve the exact inherited dispatch boundary')
    source = source.replace(anchor, insertion + anchor, 1)
    anchor = 'function(teaql_finalize_historical_query)\n'
    insertion = '''    get_property(binding_rows GLOBAL PROPERTY TEAQL_CURRENT_BINDING_JOIN_TESTS)
    foreach(row IN LISTS binding_rows)
        string(REPLACE "|" ";" entry "${row}")
        list(GET entry 0 name)
        list(GET entry 1 directory)
        set_property(TEST ${name} DIRECTORY ${directory} APPEND PROPERTY LABELS
            current_source_binding_8_2_0 versioned_comparison_join)
    endforeach()
'''
    require(source.count(anchor) == 1, 'Preserve every preceding finalization body')
    return source.replace(anchor, anchor + insertion, 1).encode()


def expected_helper_source():
    name = 'tests/migration_8_2_0/historical_inherited_business_routing.py'
    source = predecessor()['files'][name]['source']
    for anchor, insertion in [
        ('def restore_source(name, body):\n',
         '    from current_comparison_bindings import restore_routing_source\n'
         '    body = restore_routing_source(name, body)\n'),
        ('def restore_parent_inventory(document, build, profile):\n',
         '    from current_comparison_bindings import restore_join_inventory\n'
         '    document = restore_join_inventory(document, build, profile)\n')]:
        require(source.count(anchor) == 1, 'Keep the exact preceding routing helper')
        source = source.replace(anchor, anchor + insertion, 1)
    return source.encode()


def restore_routing_source(name, body):
    from isolated_test_registration import restore_cmake_source
    body = restore_cmake_source(name, body)
    if name != 'cmake/historical_query.cmake':
        return body
    previous = predecessor()['files'][name]['source'].encode()
    require(type(body) is bytes and body in (previous, expected_routing_source()),
            'Only the exact two versioned join routes may extend current CMake')
    return previous


def parent_inventory(profile):
    require(profile in ('native', 'modules_native'), 'Select a qualified current frontend')
    row = predecessor()['inventories'][profile]
    path = ROOT / row['path']
    require(digest(path) == row['sha256'], 'Keep the complete preceding actual registry')
    return strict_json(gzip.decompress(path.read_bytes()).decode())


def expected_row(row, profile):
    result = copy.deepcopy(row)
    result['command'] = [row['command'][0], '-B', str(PROGRAM), '--profile', profile,
                         '--join', JOINS[row['name']]]
    props = properties(result)
    props['LABELS'] = sorted(set(props.get('LABELS', [])) | LABELS)
    result['properties'] = [{'name': key, 'value': value} for key, value in sorted(props.items())]
    return result


def restore_join_inventory(document, build, profile):
    from isolated_test_registration import restore_registry
    document = restore_registry(document, build, profile)
    before, actual = inventory(parent_inventory(profile)), inventory(document)
    require(set(before) <= set(actual), 'Preserve every current and historical test registration')
    additional = set(actual) - set(before)
    historical_programs = {argument for row in before.values()
                           if 'historical_5_0_6' in properties(row).get('LABELS', [])
                           for argument in row.get('command', []) if argument.endswith('.py')}
    for name in additional:
        row = actual[name]
        props = properties(row)
        require(name.startswith('migration_8_2_0_')
                and 'migration_8_2_0' in props.get('LABELS', [])
                and 'historical_5_0_6' not in props.get('LABELS', [])
                and not any(props.get(key) for key in
                            ['FIXTURES_SETUP', 'FIXTURES_REQUIRED', 'FIXTURES_CLEANUP', 'DEPENDS'])
                and not props.get('DISABLED') and 'SKIP_RETURN_CODE' not in props
                and not historical_programs.intersection(row.get('command', []))
                and str(PROGRAM) not in row.get('command', []),
                'Only independent current tests may extend the preceding registry: ' + name)
    normalize = row_normalizer(build, before[next(iter(JOINS))]['command'][0])
    output = copy.deepcopy(document)
    # Earlier immutable guards retain their complete prior view after the new
    # independent rows have been validated. Actual CTest registrations stay intact.
    output['tests'] = [row for row in output['tests'] if row['name'] not in additional]
    restored = inventory(output)
    for name in before:
        wanted = expected_row(before[name], profile) if name in JOINS else before[name]
        left, right = normalize(actual[name]), normalize(wanted)
        if 'command' not in right:
            left.pop('command', None)
        require(same(left, right), 'A join route or protected registration changed: ' + name)
        if name in JOINS:
            restored[name].clear()
            restored[name].update(copy.deepcopy(before[name]))
    callers = {name for name, row in actual.items() if str(PROGRAM) in row.get('command', [])}
    require(callers == set(JOINS), 'Only the two qualified current joins may call this program')
    return output


def artifact(name):
    path = ROOT / name
    require(path.is_file() and not path.is_symlink()
            and digest(path) == predecessor()['artifacts'][name], 'A retained source/input artifact changed: ' + name)
    data = gzip.decompress(path.read_bytes()) if path.suffix == '.gz' else path.read_bytes()
    return strict_json(data.decode())


def role(row):
    return 'historical_receipt' if 'historical_5_0_6' in properties(row).get('LABELS', []) else 'current'


def cohort_bindings(manifest, paired, tests):
    require(manifest['complete'] is True and paired['complete'] is True
            and manifest['runtime_commit'] == paired['runtime_commit'] == 'fe82a18982415f1746df9a2cf7c42f5e9abdc6d3'
            and manifest['generator_commit'] == paired['generator_commit'] == '45e1572c4956ca963410d8ea436ead3c8857087a',
            'Retain the explicit historical corpus origin')
    require(len(manifest['rows']) == 160 and len(manifest['groups']) == 35
            and len(paired['rows']) == 35
            and len({row['test'] for row in manifest['rows']}) == 160
            and sum(len(row['members']) for row in manifest['rows']) == 180,
            'Keep all comparison rows, source cohorts and member selections')
    result = []
    peers = {row['cohort']: row for row in paired['rows']}
    require(set(peers) == set(manifest['groups']), 'Keep every unique source/native pair')
    source_data = {}
    for key, group in manifest['groups'].items():
        contract = ROOT / group['contracts']
        require(digest(contract) == group['contracts_sha256'], 'A complete source cohort changed: ' + key)
        data = contract.read_bytes()
        source_data[key] = strict_json((gzip.decompress(data) if contract.suffix == '.gz' else data).decode())
        peer = peers[key]
        require(peer['source_test'] == group['source_test'] and peer['fixture'] == group['fixture']
                and peer['contracts'] == group['contracts'] and peer['contracts_sha256'] == group['contracts_sha256'],
                'Keep the original complete source/native cohort binding: ' + key)
        owner, native = tests[group['source_test']], tests[peer['test']]
        if role(native) == 'current':
            require(group['fixture'] in properties(native).get('FIXTURES_REQUIRED', []),
                    'A current native peer lost its source prerequisite: ' + key)
        if role(owner) == 'current':
            owners = [name for name, row in tests.items()
                      if group['fixture'] in properties(row).get('FIXTURES_SETUP', [])]
            require(owners == [group['source_test']], 'A current fixture lost its unique owner: ' + key)
        result.append({'cohort': key, 'source': owner['name'], 'source_role': role(owner),
                       'native': native['name'], 'native_role': role(native)})
    for row in manifest['rows']:
        test = tests[row['test']]
        require(row['members'] and len({json.dumps(member['pointer']) for member in row['members']})
                == len(row['members']), 'Keep every unique source-member selection')
        for member in row['members']:
            value = source_data[row['cohort']]
            for key in member['pointer']:
                require(type(value) is dict and key in value
                        or type(value) is list and type(key) is int and 0 <= key < len(value),
                        'A selected source member is missing')
                value = value[key]
            require(hashlib.sha256(json.dumps(value, sort_keys=True).encode()).hexdigest()
                    == member['value_sha256'], 'A selected source projection changed')
        if role(test) == 'current':
            require(set(row['required_fixtures']) <= set(properties(test).get('FIXTURES_REQUIRED', [])),
                    'A current comparison lost its complete source prerequisites: ' + row['test'])
    return result


def narrow_binding(tests):
    initial, corpus, execution = artifact(NARROW_INITIAL), artifact(NARROW_CORPUS), artifact(NARROW_EXECUTION)
    for name in ['scripts/narrow_integer_source_admission_5_0_6.py',
                 'tests/parity/compare_narrow_integer_codec_5_0_6.py',
                 'tests/parity/narrow_integer_codec_probe.cpp', 'tests/parity/narrow_integer_codec_5_0_6.rs',
                 'teaql_runtime/include/teaql/runtime/generated_scalar_codec.hpp']:
        require(digest(ROOT / name) == initial['inputs_after']['runtime:' + name],
                'Preserve the qualified narrow codec source: ' + name)
    require(len(corpus['cases']) == 376 and execution['complete'] is True
            and execution['diagnosis'] is False and execution['mismatches'] == []
            and same(execution['cases'], [row['input'] for row in corpus['cases']])
            and same(execution['original'], [row['expected'] for row in corpus['cases']])
            and same(execution['original'], execution['cpp']), 'Keep all 376 complete original narrow observations')
    fixture, comparison = tests['narrow_integer_codec_source_contracts'], tests['narrow_integer_codec_rust_parity']
    require(properties(fixture).get('FIXTURES_SETUP') == ['narrow_integer_codec']
            and properties(fixture).get('RUN_SERIAL') is True
            and properties(fixture).get('TIMEOUT') == 180
            and properties(comparison).get('FIXTURES_REQUIRED') == ['narrow_integer_codec']
            and properties(comparison).get('DEPENDS') == [fixture['name']],
            'Preserve the complete current narrow source/execution prerequisite')
    return 376


def validate_join(document, build, profile, kind):
    require(kind in ('custom', 'paired'), 'Select an explicit current join responsibility')
    restore_join_inventory(document, build, profile)
    from historical_query_current_bindings import pinned_inputs
    pins = pinned_inputs()
    tests = inventory(document)
    cohorts = cohort_bindings(artifact(MANIFEST), artifact(PAIRED), tests)
    narrow = narrow_binding(tests)
    keywords = artifact(KEYWORDS)
    require(keywords['complete'] is True and len(keywords['observations']) == 10
            and keywords['owned_directory_removed'] is True,
            'Keep the independently executed current keyword policy evidence')
    for name, checksum in predecessor()['current_keyword_sources'].items():
        require(digest(ROOT.parent / 'teaql_code_gen_cpp' / name) == checksum,
                'A qualified current keyword source changed: ' + name)
    return {'join': kind, 'profile': profile, 'source_cohorts': len(cohorts),
            'custom_comparisons': 160, 'selected_source_members': 180, 'narrow_observations': narrow,
            'production_inputs': len(pins['production_sha256']),
            'acceptance_inputs': len(pins['acceptance_sha256']), 'cohorts': cohorts,
            'historical_keyword_java_execution_relabelled': False,
            'runtime_execution_claimed': False, 'whole_goal_complete': False}


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--profile', choices=['native', 'modules_native'], required=True)
    parser.add_argument('--join', dest='kind', choices=['custom', 'paired'], required=True)
    args = parser.parse_args()
    build = ROOT / ('build_native_current' if args.profile == 'native' else 'build_modules_native')
    document = strict_json(subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'], text=True))
    print(json.dumps(validate_join(document, build, args.profile, args.kind)))


if __name__ == '__main__':
    main()
