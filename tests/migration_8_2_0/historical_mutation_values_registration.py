"""Admit only the complete new historical family, preserving preceding rows."""
import argparse
import copy
import gzip
import hashlib
import json
from pathlib import Path
import subprocess
import sys
from historical_logging_registration import properties
from historical_mutation_values import ROOT, require, digest
from stream_capture_decision_contract import same, strict_json

CONTRACT = ROOT / 'docs/parity/v8_2_0/historical_mutation_values_routing_contracts.json'
CONTRACT_SHA256 = 'c34c017494ece337984534b19b7294a1b29ebcdb1410e10b2407dc92d289699f'
PROGRAM = ROOT / 'tests/migration_8_2_0/historical_mutation_values.py'
SETUP = 'historical_5_0_6_mutation_values_checkpoint'
FIXTURE = 'historical_mutation_values_5_0_6'
LABELS = {'historical_5_0_6', 'historical_native64', 'mutation_values'}
PREFIX = 'migration_8_2_0_historical_mutation_values_'


def load_contract():
    require(digest(CONTRACT) == CONTRACT_SHA256, 'The complete qualified routing contract is required')
    return strict_json(CONTRACT.read_text())


def parent_inventory(profile):
    specification = load_contract()['profiles'][profile]
    path = ROOT / specification['before_inventory']
    require(digest(path) == specification['before_sha256'], 'Preceding complete registry differs')
    return strict_json(gzip.decompress(path.read_bytes()).decode())


def row_normalizer(build, python):
    # Resolve immutable prefixes once, rather than issuing filesystem lookups
    # for every scalar in every protected row and every corruption control.
    prefix = str(Path(build).resolve())
    root = str(ROOT)
    def normalize(value):
        if type(value) is str:
            if value == python:
                return '@PYTHON@'
            return value.replace(prefix, '@BUILD@').replace(root, '@SOURCE@')
        if type(value) is list:
            return [normalize(item) for item in value]
        if type(value) is dict:
            return {key: normalize(item) for key, item in value.items()}
        return value
    return lambda row: normalize({key: row[key] for key in ['name', 'command', 'properties'] if key in row})


def validate_registration(document, build, profile, evidence):
    if any(row.get('name') == 'historical_5_0_6_query_checkpoint' for row in document.get('tests', [])):
        from historical_query_active_routing import restore_parent_inventory as restore_query_parent
        document = restore_query_parent(document, build, profile)
    contract = load_contract()
    require(profile in contract['profiles'], 'Explicit qualified frontend required')
    before_rows = parent_inventory(profile)['tests']
    before = {row['name']: row for row in before_rows}
    rows = document.get('tests') if type(document) is dict else None
    require(type(rows) is list and all(type(row) is dict and type(row.get('name')) is str for row in rows), 'Complete actual registry required')
    tests = {row['name']: row for row in rows}
    require(len(tests) == len(rows), 'CTest names must be unique')
    additions = {SETUP} | {PREFIX + mode + '_' + kind for mode in ['ordinary', 'optimized'] for kind in ['registration', 'controls']}
    require(set(before) | additions <= set(tests), 'Keep every preceding check and complete qualified family')
    setup = tests[SETUP]
    command = setup.get('command', [])
    require(len(command) == 7 and Path(command[0]).resolve() == Path(sys.executable).resolve(), 'Configured Python interpreter required')
    python = command[0]
    base = [python, '-B', str(PROGRAM), '--record-directory', str(Path(evidence).resolve())]
    require(command == base + ['--check-test', 'mutation_debug_rust_parity'], 'Fixture must consume a complete original receipt without compilation')
    props = properties(setup)
    require(set(props.get('LABELS', [])) == LABELS | {'checked_receipt'} and props.get('RUN_SERIAL') is True
            and props.get('FIXTURES_SETUP') == [FIXTURE] and not props.get('FIXTURES_REQUIRED')
            and props.get('TIMEOUT') == 60 and not props.get('DISABLED') and 'SKIP_RETURN_CODE' not in props,
            'One explicit non-skipping original fixture required')
    names = contract['native'] + (contract['module'] if profile == 'modules_native' else [])
    for name in names:
        row = tests[name]
        props = properties(row)
        require(row.get('command') == base + ['--check-test', name] and props.get('FIXTURES_REQUIRED') == [FIXTURE]
                and set(props.get('LABELS', [])) == LABELS and props.get('TIMEOUT') == 60
                and props.get('ENVIRONMENT') == ['TEAQL_LOG_ENDPOINT=off'] and set(props.get('DEPENDS', [])) <= {SETUP}
                and not props.get('FIXTURES_SETUP') and not props.get('DISABLED') and 'SKIP_RETURN_CODE' not in props,
                'Wrong original observer route: ' + name)
    protected = set(before) - set(names)
    before_build = ROOT / contract['profiles'][profile]['build_directory']
    before_normalize = row_normalizer(before_build, python)
    actual_normalize = row_normalizer(build, python)
    unbuilt = 0
    for name in protected:
        expected = before_normalize(before[name])
        actual = actual_normalize(tests[name])
        if 'command' not in expected:
            actual.pop('command', None)
            unbuilt += 1
        require(same(actual, expected), 'Unrelated current/shared registration changed: ' + name)
    owners = {name for name, row in tests.items() if FIXTURE in properties(row).get('FIXTURES_SETUP', [])}
    consumers = {name for name, row in tests.items() if FIXTURE in properties(row).get('FIXTURES_REQUIRED', [])}
    callers = {name for name, row in tests.items() if str(PROGRAM) in row.get('command', [])}
    require(owners == {SETUP} and consumers == set(names) and callers == set(names) | {SETUP}, 'No unrelated test may consume or own this history')
    return {'profile': profile, 'delegated_checks': len(names), 'protected_rows': len(protected),
            'unbuilt_rows_without_execution_evidence': unbuilt, 'current_runtime_acceptance': False}


def restore_parent_inventory(document, build, profile):
    """A qualified adapter for earlier guards; never changes their frozen tables."""
    rows = document.get('tests', []) if type(document) is dict else []
    setup = next((row for row in rows if row.get('name') == SETUP), None)
    require(setup is not None, 'An explicit new historical fixture is required')
    command = setup.get('command', [])
    require(len(command) == 7, 'The complete new receipt route is required')
    validate_registration(document, build, profile, Path(command[4]))
    parent = {row['name']: row for row in parent_inventory(profile)['tests']}
    contract = load_contract()
    names = set(contract['native'] + (contract['module'] if profile == 'modules_native' else []))
    result = copy.deepcopy(document)
    for index, row in enumerate(result['tests']):
        if row['name'] in names:
            result['tests'][index] = copy.deepcopy(parent[row['name']])
    return result


def controls(document, build, profile, evidence):
    def rejects(action):
        try:
            action()
        except (ValueError, TypeError, KeyError, OSError, RuntimeError):
            return
        raise ValueError('A corrupt historical route was admitted')
    name = load_contract()['native'][0]
    kinds = ['missing', 'duplicate', 'command', 'fixture', 'label', 'skip', 'disabled', 'timeout',
             'owner', 'duplicate_owner', 'current_consumer', 'current_command', 'unrelated', 'new_caller']
    for kind in kinds:
        bad = copy.deepcopy(document)
        rows = {row['name']: row for row in bad['tests']}
        row = rows[name]
        def prop(target, key, value):
            target['properties'] = [item for item in target['properties'] if item['name'] != key] + [{'name': key, 'value': value}]
        if kind == 'missing': bad['tests'].remove(row)
        elif kind == 'duplicate': bad['tests'].append(copy.deepcopy(row))
        elif kind == 'command': row['command'].append('--invented')
        elif kind == 'fixture': prop(row, 'FIXTURES_REQUIRED', ['declared_core_driver_source'])
        elif kind == 'label': prop(row, 'LABELS', ['migration_8_2_0'])
        elif kind == 'skip': prop(row, 'SKIP_RETURN_CODE', 0)
        elif kind == 'disabled': prop(row, 'DISABLED', True)
        elif kind == 'timeout': prop(row, 'TIMEOUT', 1)
        elif kind == 'owner': bad['tests'].remove(rows[SETUP])
        elif kind == 'duplicate_owner': prop(rows['mutation_model_api_contracts'], 'FIXTURES_SETUP', [FIXTURE])
        elif kind == 'current_consumer': prop(rows['mutation_model_api_contracts'], 'FIXTURES_REQUIRED', [FIXTURE])
        elif kind == 'current_command': rows['mutation_model_api_contracts']['command'] = list(row['command'])
        elif kind == 'unrelated': rows['parity_declared_core_driver_contracts']['command'].append('--invented')
        else:
            invented = copy.deepcopy(row); invented['name'] = 'unqualified_historical_caller'; invented['properties'] = []
            bad['tests'].append(invented)
        rejects(lambda: validate_registration(bad, build, profile, evidence))
    return len(kinds)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--profile', required=True)
    parser.add_argument('--evidence', type=Path, required=True)
    parser.add_argument('--registration', action='store_true')
    parser.add_argument('--controls', action='store_true')
    args = parser.parse_args()
    require(args.registration != args.controls, 'Exactly one gate mode required')
    document = strict_json(subprocess.check_output(['ctest', '--test-dir', str(args.build), '--show-only=json-v1'], text=True))
    result = validate_registration(document, args.build, args.profile, args.evidence)
    if args.controls:
        result['corruptions_rejected'] = controls(document, args.build, args.profile, args.evidence)
    print(json.dumps(result))


if __name__ == '__main__':
    main()
