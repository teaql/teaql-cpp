"""Preserve current importing execution while routing the reviewed original epochs."""
import argparse
import copy
import gzip
import hashlib
import json
from pathlib import Path
import subprocess

from historical_imported_epoch import qualified_epoch
from historical_native_epoch import ROOT, strict_json, require
from historical_mutation_values_registration import row_normalizer
from historical_query_complete_routing_preparation import inventory, properties

BASE = ROOT / 'measurements/migration/2026_11_23_rust_8_2_0'
PREDECESSOR = BASE / 'm7_imported_epoch_routing_predecessor.json'
PREDECESSOR_SHA256 = '1d137d164d053b3f362afc50898ba3587b858c5bd3a5913942805021c58baeff'
CMAKE = 'cmake/historical_query.cmake'
GATE = 'tests/migration_8_2_0/historical_native_epoch_routing.py'
PROGRAM = Path(__file__).resolve()
EPOCH = ROOT / 'tests/migration_8_2_0/historical_imported_epoch.py'
LABELS = {'historical_5_0_6', 'historical_importing', 'original_importing_epoch'}
ASSETS = {
    'cmake/historical_imported_epoch.cmake':
        '8b1a5a9d57883b4e920d27d699cb4657b6aecca7fd597691e4b8b49ad2baf523',
    'tests/migration_8_2_0/historical_imported_epoch.py':
        'c366c308a687656080325dddc2f1a033d0cf63a89d3b6f884640d4eee219e831',
    'tests/migration_8_2_0/check_historical_imported_epoch.py':
        '005495680cec50027ff3ad197d44dc6f08ad8de46a8dbdd0c71a70fb2fbcd44c',
}


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def predecessor():
    require(digest(PREDECESSOR) == PREDECESSOR_SHA256,
            'Preserve the complete importing registration/source predecessor')
    value = strict_json(PREDECESSOR.read_bytes())
    require(value['schema'] == 'teaql.cpp.m7.imported_epoch_routing_predecessor.v1'
            and value['complete'] is True and value['routing_active'] is False,
            'Invalid original importing routing predecessor')
    return value


def replace_once(source, before, after):
    require(source.count(before) == 1, 'An exact importing dispatch insertion point changed')
    return source.replace(before, after, 1)


def expected_source(name):
    require(name in (CMAKE, GATE), 'Unknown importing routing source owner')
    source = predecessor()['files'][name]['source']
    if name == CMAKE:
        old = 'function(teaql_query_add_test)\n'
        source = replace_once(source, old, old
            + '    if(ARGV0 STREQUAL "NAME")\n'
            + '        teaql_imported_epoch_add_test(teaql_imported_handled "${ARGV1}")\n'
            + '        if(teaql_imported_handled)\n'
            + '            return()\n'
            + '        endif()\n'
            + '    endif()\n')
        return (source + '\ninclude(${PROJECT_SOURCE_DIR}/cmake/historical_imported_epoch.cmake)\n').encode()
    for function in ('validate_source_transition', 'restore_cmake_source'):
        anchor = 'def ' + function + '(name, body):\n'
        source = replace_once(source, anchor, anchor
            + '    from historical_imported_epoch_routing import restore_source\n'
            + '    body = restore_source(name, body)\n')
    for function in ('validate_registration', 'restore_registry'):
        anchor = 'def ' + function + '(document, build, profile):\n'
        source = replace_once(source, anchor, anchor
            + '    from historical_imported_epoch_routing import restore_registry as restore_imported_registry\n'
            + '    document = restore_imported_registry(document, build, profile)\n')
    source = replace_once(source, '    old_root = str(Path(old_build).parent)\n',
                          '    old_root = str(Path(old_build).parent)\n'
                          '    new_build = str(Path(build).resolve())\n')
    source = replace_once(source,
        'return item.replace(old_build, str(Path(build).resolve())).replace(old_root, str(ROOT))',
        'return item.replace(old_build, new_build).replace(old_root, str(ROOT))')
    source = replace_once(source,
        'result = copy.deepcopy(parent_inventory(build, profile))',
        'result = parent_inventory(build, profile)')
    source = replace_once(source, 'ASSETS = {\n', 'REGISTRATION_PROGRAMS = {\n    "logging": "tests/migration_8_2_0/current_logging_registration.py",\n    "entity_runtime": "tests/migration_8_2_0/current_entity_runtime_registration.py",\n}\nREGISTRATION_TESTS = {"migration_8_2_0_historical_" + family + "_" + mode + "_registration"\n                      for family in REGISTRATION_PROGRAMS for mode in ("ordinary", "optimized")}\nASSETS = {\n')
    source = replace_once(source, '}\n\n\ndef digest(path):', "    'tests/migration_8_2_0/current_logging_registration.py': 'bb48be3af36376e16e81a340c57a7b525afd2a17ee5d95d44b0a992250fba34e',\n    'tests/migration_8_2_0/current_entity_runtime_registration.py': '8ea9b15346500ad99e39443569d20d9ec63757ee6444c48552c0d3baa3bb7f08',\n    'cmake/historical_logging.cmake': '09ff3ed212556baaccf98fecd530ab6021824690bb56a4ce03c592e478f252a0',\n    'cmake/historical_entity_runtime.cmake': 'c0f15967df891919422ffea1a0d5577dc12cde53272c9114ca4c272fd3ae7d41',\n}\n\n\ndef digest(path):")
    source = replace_once(source, '    for mode in ("ordinary", "optimized"):\n        for kind in ("registration", "controls"):', '    for family, program in REGISTRATION_PROGRAMS.items():\n        previous = str(ROOT / ("tests/migration_8_2_0/historical_" + family + "_registration.py"))\n        for mode in ("ordinary", "optimized"):\n            command = before["migration_8_2_0_historical_" + family + "_" + mode + "_registration"]["command"]\n            require(command.count(previous) == 1, "Preserve the exact original registration command")\n            command[command.index(previous)] = str(ROOT / program)\n    for mode in ("ordinary", "optimized"):\n        for kind in ("registration", "controls"):')
    source = replace_once(source, '    changed = set(qualified_epoch()) | (set(RESOURCE_TESTS) & set(before))', '    changed = set(qualified_epoch()) | (set(RESOURCE_TESTS) & set(before)) | REGISTRATION_TESTS')
    return source.encode()


def validate_assets():
    for name, checksum in ASSETS.items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink() and digest(path) == checksum,
                'An importing observer asset changed: ' + name)


def validate_source_transition(name, body):
    require(name in (CMAKE, GATE) and type(body) is bytes and body == expected_source(name),
            'Only the exact importing dispatch/source successor is qualified')


def validate_sources(prepared=False):
    validate_assets()
    for name in (CMAKE, GATE):
        body = (ROOT / name).read_bytes()
        expected = predecessor()['files'][name]['source'].encode() if prepared else expected_source(name)
        require(body == expected, 'An importing registration/source owner changed: ' + name)


def restore_source(name, body):
    if name not in (CMAKE, GATE):
        return body
    before = predecessor()['files'][name]['source'].encode()
    if body == before:
        return body
    validate_source_transition(name, body)
    validate_assets()
    return before


def parent_inventory(build, profile):
    require(profile in ('native', 'modules_native'), 'Select a supported native frontend')
    value = predecessor()['profiles'][profile]
    path = ROOT / value['path']
    require(digest(path) == value['sha256'], 'The complete preceding importing registry changed')
    document = strict_json(gzip.decompress(path.read_bytes()))
    require(len(inventory(document)) == value['test_count'], 'Incomplete preceding importing registry')
    old_build = value['build_directory']
    old_root = str(Path(old_build).parent)
    new_build = str(Path(build).resolve())

    def relocate(item):
        if type(item) is str:
            return item.replace(old_build, new_build).replace(old_root, str(ROOT))
        if type(item) is list:
            return [relocate(child) for child in item]
        if type(item) is dict:
            return {key: relocate(child) for key, child in item.items()}
        return item

    return relocate(document)


def new_names():
    return {'module_migration_8_2_0_imported_epoch_' + mode + '_' + kind
            for mode in ('ordinary', 'optimized') for kind in ('registration', 'controls')}


def current_parent_inventory(build, profile):
    result = parent_inventory(build, profile)
    from historical_native_epoch_routing import REGISTRATION_PROGRAMS
    registrations = inventory(result)
    for family, program in REGISTRATION_PROGRAMS.items():
        previous = str(ROOT / ("tests/migration_8_2_0/historical_" + family + "_registration.py"))
        for mode in ("ordinary", "optimized"):
            command = registrations["migration_8_2_0_historical_" + family + "_" + mode + "_registration"]["command"]
            require(command.count(previous) == 1, "Keep the exact preceding registration command")
            command[command.index(previous)] = str(ROOT / program)
    return result


def expected_inventory(build, profile):
    result = current_parent_inventory(build, profile)
    if profile == 'native':
        return result
    rows = inventory(result)
    python = rows['historical_5_0_6_query_checkpoint']['command'][0]
    historical = set(qualified_epoch())
    require(historical <= set(rows), 'Every reviewed original importing check must remain registered')
    for name in historical:
        row = rows[name]
        row['command'] = [python, '-B', str(EPOCH), '--check-test', name]
        props = properties(row)
        props['LABELS'] = sorted(set(props.get('LABELS', [])) | LABELS)
        row['properties'] = [{'name': key, 'value': value} for key, value in sorted(props.items())]
    for mode in ('ordinary', 'optimized'):
        for kind in ('registration', 'controls'):
            command = [python, '-B', *(['-O'] if mode == 'optimized' else []), str(PROGRAM),
                       '--profile', profile, '--build', str(Path(build).resolve()), '--' + kind]
            result['tests'].append({
                'name': 'module_migration_8_2_0_imported_epoch_' + mode + '_' + kind,
                'command': command,
                'properties': [
                    {'name': 'LABELS', 'value': ['historical_routing', 'imported_epoch', 'migration_8_2_0', 'modules']},
                    {'name': 'TIMEOUT', 'value': 180.0},
                    {'name': 'WORKING_DIRECTORY', 'value': str(Path(build).resolve())},
                ],
            })
    return result


def validate_registration(document, build, profile):
    expected = inventory(expected_inventory(build, profile))
    actual = inventory(document)
    require(set(expected) <= set(actual), 'Preserve every importing check and new control')
    extra = set(actual) - set(expected)
    if extra:
        from isolated_test_registration import validate_independent_rows
        validate_independent_rows(extra, actual, expected)
        require(all(str(PROGRAM) not in actual[name].get('command', []) for name in extra),
                'An independent extension cannot alias an importing routing control')
    normalize = row_normalizer(build, expected['historical_5_0_6_query_checkpoint']['command'][0])
    for name in expected:
        require(json.dumps(normalize(actual[name]), sort_keys=True, allow_nan=False)
                == json.dumps(normalize(expected[name]), sort_keys=True, allow_nan=False),
                'A current command, historical route or fixture changed: ' + name)
    return {'complete': True, 'profile': profile, 'registered_tests': len(actual),
            'historical_importing_routes': 158 if profile == 'modules_native' else 0,
            'all_fixture_obligations_preserved': True, 'whole_goal_complete': False}


def restore_registry(document, build, profile):
    actual = inventory(document)
    if not (set(actual) & new_names() or any(str(EPOCH) in row.get('command', [])
                                            for row in actual.values())):
        return document
    require(profile == 'modules_native', 'Importing evidence cannot replace native header execution')
    validate_registration(document, build, profile)
    before = inventory(parent_inventory(build, profile))
    changed = set(qualified_epoch())
    result = copy.deepcopy(document)
    result['tests'] = [row for row in result['tests'] if row['name'] not in new_names()]
    for row in result['tests']:
        if row['name'] in changed:
            row['command'] = copy.deepcopy(before[row['name']]['command'])
            row['properties'] = copy.deepcopy(before[row['name']]['properties'])
    return result


def controls(build, profile):
    expected = expected_inventory(build, profile)
    report = validate_registration(expected, build, profile)
    normalize = row_normalizer(build, inventory(expected)['historical_5_0_6_query_checkpoint']['command'][0])
    restored = restore_registry(expected, build, profile)
    require({n: normalize(v) for n, v in inventory(restored).items()}
            == {n: normalize(v) for n, v in inventory(current_parent_inventory(build, profile)).items()},
            'Restore the preceding logical view only after complete successor validation')
    refused = 0

    def reject(action):
        nonlocal refused
        try:
            action()
        except (ValueError, RuntimeError, KeyError, TypeError):
            refused += 1
        else:
            raise ValueError('An unreviewed importing registration/source change was admitted')

    for name in (CMAKE, GATE):
        source = expected_source(name)
        require(restore_source(name, source) == predecessor()['files'][name]['source'].encode(),
                'Restore only the exact qualified importing source insertion')
        reject(lambda name=name, source=source: validate_source_transition(name, source + b'\n'))
        reject(lambda name=name: validate_source_transition(name, predecessor()['files'][name]['source'].encode()))
    names = sorted(qualified_epoch()) if profile == 'modules_native' else [next(iter(inventory(expected)))]
    current = next(n for n in inventory(expected) if n not in set(names) | new_names())
    for name in (names[0], current):
        bad = copy.deepcopy(expected)
        inventory(bad)[name]['command'].append('--unqualified')
        reject(lambda bad=bad: validate_registration(bad, build, profile))
        bad = copy.deepcopy(expected)
        bad['tests'] = [row for row in bad['tests'] if row['name'] != name]
        reject(lambda bad=bad: validate_registration(bad, build, profile))
        bad = copy.deepcopy(expected)
        inventory(bad)[name]['properties'].append({'name': 'LABELS', 'value': ['unqualified']})
        reject(lambda bad=bad: validate_registration(bad, build, profile))
    if profile == 'modules_native':
        for name in sorted(new_names()):
            bad = copy.deepcopy(expected)
            inventory(bad)[name]['command'] = inventory(bad)[current]['command'][:]
            reject(lambda bad=bad: validate_registration(bad, build, profile))
        bad = copy.deepcopy(expected)
        row = inventory(bad)['module_document_service_async_rust_parity']
        row['properties'] = [p for p in row['properties'] if p['name'] != 'FIXTURES_REQUIRED']
        reject(lambda: validate_registration(bad, build, profile))
    return dict(report, corruptions_rejected=refused, prepared_registration_checked=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--profile', choices=('native', 'modules_native'), required=True)
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--prepared', action='store_true')
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument('--registration', action='store_true')
    action.add_argument('--controls', action='store_true')
    args = parser.parse_args(argv)
    require(not args.prepared or args.controls, 'Preparation cannot claim actual registration')
    validate_sources(args.prepared)
    if args.controls:
        result = controls(args.build, args.profile)
    else:
        raw = subprocess.check_output(['ctest', '--test-dir', str(args.build), '--show-only=json-v1'])
        result = validate_registration(strict_json(raw), args.build, args.profile)
    print(json.dumps(dict(result, source_prepared=args.prepared)))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
