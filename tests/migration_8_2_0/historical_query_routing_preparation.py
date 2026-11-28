"""Inspect actual current consumers before any historical query route is installed."""
import argparse
import copy
import gzip
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import sys

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from stream_capture_decision_contract import same

FAMILY = BASE / 'historical_query_family_inventory.json'
FAMILY_SHA256 = 'cb1eab5629c380da203bc379281d6524664773c25a1312a928090b96345a18a3'
BUILD_NAMES = {'native': 'build_native_current', 'modules_native': 'build_modules_native'}
CURRENT_UNITS = ['runtime_entity_query_contracts', 'query_debug_contracts', 'query_keys_contracts']
INITIAL_OBSERVER = BASE / 'historical_query_routing_preparation_initial.py.gz'
INITIAL_OBSERVER_SHA256 = 'bc559bc2d74b70995fa110a1fd9ec41122aad2e3ad978c8098c413c0995e62cc'


def family():
    require(digest(FAMILY) == FAMILY_SHA256, 'The qualified complete family inventory changed')
    return strict_json(FAMILY.read_text())


def properties(row):
    values = row.get('properties', [])
    require(type(values) is list and all(type(value) is dict and set(value) == {'name', 'value'}
            and type(value['name']) is str for value in values), 'Invalid CTest properties')
    result = {value['name']: value['value'] for value in values}
    require(len(result) == len(values), 'CTest property names must be unique')
    for name in ['FIXTURES_SETUP', 'FIXTURES_REQUIRED', 'FIXTURES_CLEANUP', 'LABELS', 'DEPENDS', 'ENVIRONMENT']:
        if name in result:
            require(type(result[name]) is list and all(type(item) is str for item in result[name]),
                    'CTest collection properties must retain their list type: ' + name)
    return result


def inventory(value):
    rows = value.get('tests') if type(value) is dict else None
    require(type(rows) is list and rows and all(type(row) is dict and type(row.get('name')) is str
            and row['name'] for row in rows), 'The complete actual CTest inventory is required')
    tests = {row['name']: row for row in rows}
    require(len(tests) == len(rows), 'CTest names must be unique')
    for row in rows:
        properties(row)
        if 'command' in row:
            require(type(row['command']) is list and row['command'] and all(type(value) is str
                    for value in row['command']), 'Invalid actual CTest command')
    return tests


def analyze(value, profile):
    require(profile in BUILD_NAMES, 'An explicit current frontend is required')
    specification = next(row for row in family()['profiles'] if row['preset'] == profile)
    tests = inventory(value)
    requested = set(specification['tests'])
    require(requested <= set(tests), 'A complete historical observer family lost its current registration')
    already = sorted(name for name in requested if
                     'historical_5_0_6' in properties(tests[name]).get('LABELS', []))
    candidates = sorted(requested - set(already))
    require(not any(name.startswith(('migration_8_2_0_', 'module_migration_8_2_0_'))
                    for name in candidates), 'A current migration test entered a historical family')
    require(set(CURRENT_UNITS) <= set(tests), 'Current query/creation/cache unit checks must remain')
    require(not set(CURRENT_UNITS).intersection(requested), 'A current query unit became a historical comparison')
    for name in CURRENT_UNITS:
        props = properties(tests[name])
        require(not props.get('FIXTURES_REQUIRED') and
                'historical_5_0_6' not in props.get('LABELS', []), 'A current unit acquired historical evidence')
    protected_current = sorted(name for name in tests if name.startswith(
        ('migration_8_2_0_', 'module_migration_8_2_0_')))
    groups = {group for name in requested for group in properties(tests[name]).get('FIXTURES_REQUIRED', [])}
    fixtures = []
    for group in sorted(groups):
        owners = sorted(name for name, row in tests.items() if group in properties(row).get('FIXTURES_SETUP', []))
        consumers = sorted(name for name, row in tests.items() if group in properties(row).get('FIXTURES_REQUIRED', []))
        require(owners, 'A required source fixture has no owner: ' + group)
        outside = sorted(set(consumers) - requested)
        fixtures.append({'fixture': group, 'owners': owners, 'consumers': consumers,
            'outside_consumers': outside,
            'must_preserve_shared_owner': bool(outside),
            'existing_historical_fixture': group.startswith('historical_')})
    return {'schema': 'teaql.cpp.historical_query_routing_preparation.v1', 'profile': profile,
            'family_inventory_sha256': FAMILY_SHA256, 'actual_test_count': len(tests),
            'requested_original_checks': sorted(requested), 'already_historical_checks': already,
            'new_route_candidates': candidates, 'current_unit_checks': CURRENT_UNITS,
            'protected_migration_checks': protected_current,
            'protected_rows': sorted(set(tests) - set(candidates)), 'source_fixtures': fixtures,
            'scope': 'Actual registration and shared-consumer preparation; no route or execution acceptance',
            'active_routing_changed': False, 'original_execution_qualified': False,
            'whole_stage_complete': False, 'whole_goal_complete': False}


def validate(record, value, profile):
    require(same(record, analyze(value, profile)), 'A complete current/shared routing preparation changed')
    return record


def saved(profile):
    require(profile in BUILD_NAMES, 'An explicit saved frontend is required')
    stem = BASE / ('historical_query_current_' + profile + '_before')
    path, archive = stem.with_suffix('.json'), stem.with_suffix('.json.gz')
    record = strict_json(path.read_text())
    require(record.get('inventory_path') == str(archive.relative_to(ROOT))
            and record.get('inventory_sha256') == digest(archive), 'The complete actual inventory archive changed')
    initial = gzip.decompress(INITIAL_OBSERVER.read_bytes())
    require(hashlib.sha256(initial).hexdigest() == INITIAL_OBSERVER_SHA256,
            'The initial observed preparation source changed')
    require(record.get('observer_sha256') in [INITIAL_OBSERVER_SHA256, digest(Path(__file__))],
            'Unknown preparation observer source')
    value = strict_json(gzip.decompress(archive.read_bytes()).decode())
    base = {key: item for key, item in record.items() if key not in
            ['inventory_path', 'inventory_sha256', 'observer_sha256']}
    validate(base, value, profile)
    return record, value


def controls(value, profile):
    expected = analyze(value, profile)
    spec = importlib.util.spec_from_file_location('imported_query_routing_preparation', Path(__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    changes = []
    for key in ['requested_original_checks', 'new_route_candidates', 'already_historical_checks',
                'protected_migration_checks', 'protected_rows', 'source_fixtures', 'current_unit_checks']:
        changed = copy.deepcopy(expected)
        changed[key] = []
        changes.append(changed)
    for key in ['active_routing_changed', 'original_execution_qualified', 'whole_stage_complete', 'whole_goal_complete']:
        changed = copy.deepcopy(expected)
        changed[key] = True
        changes.append(changed)
    changed = copy.deepcopy(expected)
    changed['source_fixtures'][0]['outside_consumers'] = ['invented']
    changes.append(changed)
    rejected = 0
    for module in [sys.modules[__name__], imported]:
        module.validate(expected, value, profile)
        for changed in changes:
            try:
                module.validate(changed, value, profile)
            except ValueError:
                rejected += 1
            else:
                raise ValueError('A weakened or relabeled current routing preparation was admitted')
    for kind in ['duplicate', 'missing_current', 'current_history', 'historical_migration',
                 'scalar_labels', 'scalar_fixtures', 'duplicate_property']:
        changed = copy.deepcopy(value)
        rows = {row['name']: row for row in changed['tests']}
        if kind == 'duplicate':
            changed['tests'].append(copy.deepcopy(changed['tests'][0]))
        elif kind == 'missing_current':
            changed['tests'].remove(rows[CURRENT_UNITS[0]])
        elif kind == 'current_history':
            row = rows[CURRENT_UNITS[0]]
            row['properties'] = [item for item in row.get('properties', []) if item['name'] != 'LABELS']
            row['properties'].append({'name': 'LABELS', 'value': ['historical_5_0_6']})
        elif kind == 'historical_migration':
            row = rows[expected['new_route_candidates'][0]]
            row['name'] = 'migration_8_2_0_relabelled_query'
        elif kind in ['scalar_labels', 'scalar_fixtures']:
            row = rows[expected['new_route_candidates'][0]]
            key = 'LABELS' if kind == 'scalar_labels' else 'FIXTURES_REQUIRED'
            row['properties'] = [item for item in row.get('properties', []) if item['name'] != key]
            row['properties'].append({'name': key, 'value': 'historical_5_0_6'})
        else:
            row = rows[CURRENT_UNITS[0]]
            row.setdefault('properties', []).extend([{'name': 'LABELS', 'value': []}, {'name': 'LABELS', 'value': []}])
        try:
            analyze(changed, profile)
        except ValueError:
            rejected += 1
        else:
            raise ValueError('A corrupt actual current registration was admitted')
    return rejected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', choices=BUILD_NAMES, required=True)
    parser.add_argument('--inventory', type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--record', action='store_true')
    mode.add_argument('--check-record', action='store_true')
    mode.add_argument('--controls', action='store_true')
    args = parser.parse_args()
    if args.check_record:
        require(args.inventory is None, 'The recorded inventory cannot be replaced during validation')
        report, value = saved(args.profile)
        print(json.dumps({'profile': args.profile, 'complete_recorded_inventory_verified': True,
                          'active_routing_changed': report['active_routing_changed']}))
        return
    if args.inventory is not None:
        raw = gzip.decompress(args.inventory.read_bytes()) if args.inventory.suffix == '.gz' else args.inventory.read_bytes()
    else:
        raw = subprocess.check_output(['ctest', '--test-dir', str(ROOT / BUILD_NAMES[args.profile]), '--show-only=json-v1'])
    value = strict_json(raw.decode())
    report = analyze(value, args.profile)
    if args.controls:
        print(json.dumps({'profile': args.profile, 'optimized': bool(sys.flags.optimize),
                          'imported_corruptions_rejected': controls(value, args.profile)}))
        return
    if args.record:
        stem = BASE / ('historical_query_current_' + args.profile + '_before')
        record_path = stem.with_suffix('.json')
        archive = stem.with_suffix('.json.gz')
        require(not record_path.exists() and not archive.exists(), 'Current preparation receipts are immutable')
        archive.write_bytes(gzip.compress(raw, mtime=0))
        report['inventory_path'] = str(archive.relative_to(ROOT))
        report['inventory_sha256'] = digest(archive)
        report['observer_sha256'] = digest(Path(__file__))
        record_path.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({'profile': args.profile, 'existing_historical': len(report['already_historical_checks']),
        'new_route_candidates': len(report['new_route_candidates']),
        'shared_fixtures': sum(row['must_preserve_shared_owner'] for row in report['source_fixtures']),
        'protected_migration_checks': len(report['protected_migration_checks'])}))


if __name__ == '__main__':
    main()
