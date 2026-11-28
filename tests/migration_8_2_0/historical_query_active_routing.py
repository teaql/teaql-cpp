"""Explicit original-query routes, current shared guards and protected registrations."""
import argparse
import copy
import gzip
import json
from pathlib import Path
import subprocess
import sys

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_query_complete_routing_preparation import inventory, properties
from historical_mutation_values_registration import row_normalizer
from stream_capture_decision_contract import same

CONTRACT = ROOT / 'docs/parity/v8_2_0/historical_query_active_roles.json'
CONTRACT_SHA256 = '5abc70e497d54866d621205079ac05126830d670bda8fbeedbe528a54d999155'
PROGRAM = Path(__file__).resolve()
SETUP = 'historical_5_0_6_query_checkpoint'
FIXTURE = 'historical_query_5_0_6'
PREFIX = 'migration_8_2_0_historical_query_'
LABELS = {'historical_5_0_6', 'historical_native64', 'query_observers'}


def contract():
    require(digest(CONTRACT) == CONTRACT_SHA256, 'Preserve the complete qualified query role inventory')
    value = strict_json(CONTRACT.read_text())
    proof = BASE / 'historical_query_profile_comparison_witnesses.json'
    require(digest(proof) == '67976cd42171eaf26fba81f0f9a41c33ea795f5853414d49a5504e97563c0010',
            'Preserve complete exact-input debug-profile comparison witnesses')
    witness = strict_json(proof.read_text())
    require(same(value['profiles']['native'].get('additional_comparison_witnesses'), witness['entries'])
            and not value['profiles']['modules_native'].get('additional_comparison_witnesses'),
            'Only the two complete previously executed debug corpora may use an equivalent witness')
    for entry in witness['entries'].values():
        require(digest(ROOT / entry['corpus']) == entry['corpus_sha256']
                and entry['original_check'] == 'profile_public_cli_source_rust_parity'
                and entry['original_contract']['profile'] == 'debug'
                and entry['original_contract']['expected_key'] == 'expected',
                'Preserve every input and expected outcome in the debug witness')
    return value


def profile_spec(profile):
    require(profile in ['native', 'modules_native'], 'Explicit qualified frontend required')
    return contract()['profiles'][profile]


def admission_program(profile):
    filename = 'historical_query_native_admission.py' if profile == 'native' else 'historical_query_module_admission.py'
    return ROOT / 'tests/migration_8_2_0' / filename


def parent_inventory(profile):
    value = profile_spec(profile)
    path = ROOT / value['before_inventory']
    require(digest(path) == value['before_inventory_sha256'], 'Keep the entire preceding registry')
    return strict_json(gzip.decompress(path.read_bytes()).decode())


def changed_names(profile):
    value = profile_spec(profile)
    return set(value['comparison_tests']) | set(value['historical_source_owners']) | set(value['current_shared_source_owners'])


def validate_registration(document, build, profile):
    from historical_inherited_business_routing import restore_parent_inventory as restore_inherited_parent
    document = restore_inherited_parent(document, build, profile)
    from historical_sql_query_routing import restore_parent_inventory as restore_sql_query_parent
    document = restore_sql_query_parent(document, build, profile)
    value = profile_spec(profile)
    target_file = Path(build) / 'historical_query_target_roles.txt'
    targets = target_file.read_text().strip().split(';')
    require(targets == value['historical_only_targets'],
            'Every exclusive observer target must be an explicitly declared receipt target')
    before = inventory(parent_inventory(profile))
    actual = inventory(document)
    additions = {SETUP} | {PREFIX + mode + '_' + kind for mode in ['ordinary', 'optimized']
                           for kind in ['registration', 'controls']}
    require(set(before) | additions <= set(actual), 'Keep every preceding test and all new route checks')
    setup = actual[SETUP]
    python = setup.get('command', [''])[0]
    require(Path(python).resolve() == Path(sys.executable).resolve(), 'Use the configured Python interpreter')
    base = [python, '-B', str(admission_program(profile))]
    require(setup.get('command') == base, 'The new fixture only verifies the complete original receipt')
    setup_properties = properties(setup)
    require(setup_properties.get('FIXTURES_SETUP') == [FIXTURE]
            and set(setup_properties.get('LABELS', [])) == LABELS | {'checked_receipt'}
            and setup_properties.get('RUN_SERIAL') is True and setup_properties.get('TIMEOUT') == 60
            and not setup_properties.get('DISABLED') and 'SKIP_RETURN_CODE' not in setup_properties
            and not setup_properties.get('FIXTURES_REQUIRED'), 'One bounded non-skipping receipt fixture required')
    delegated = set(value['comparison_tests']) | set(value['historical_source_owners'])
    for name in delegated:
        row = actual[name]
        props = properties(row)
        witness = value.get('additional_comparison_witnesses', {}).get(name, {}).get('original_check', name)
        require(row.get('command') == base + ['--check-test', witness], 'Wrong original receipt route: ' + name)
        require(set(props.get('LABELS', [])) == LABELS and props.get('FIXTURES_REQUIRED') == [FIXTURE]
                and not props.get('FIXTURES_SETUP') and not props.get('FIXTURES_CLEANUP')
                and set(props.get('DEPENDS', [])) <= {SETUP} and props.get('TIMEOUT') == 60
                and props.get('ENVIRONMENT') == ['TEAQL_LOG_ENDPOINT=off']
                and not props.get('DISABLED') and 'SKIP_RETURN_CODE' not in props,
                'Historical observers cannot borrow current source gates or skip execution: ' + name)
    normalize = row_normalizer(build, python)
    for name in value['current_shared_source_owners']:
        row = actual[name]
        wanted = copy.deepcopy(before[name])
        wanted['command'] = [python, '-B', str(PROGRAM), '--profile', profile, '--guard', name]
        props = properties(wanted)
        labels = sorted(set(props.get('LABELS', [])) | {'current_source_binding_8_2_0'})
        wanted['properties'] = sorted(
            [entry for entry in wanted['properties'] if entry['name'] != 'LABELS'] + [
                {'name': 'LABELS', 'value': labels}], key=lambda entry: entry['name'])
        require(same(normalize(row), normalize(wanted)), 'A shared current source owner changed its obligations: ' + name)
    for name in set(before) - changed_names(profile):
        wanted = normalize(before[name])
        row = normalize(actual[name])
        if 'command' not in wanted:
            row.pop('command', None)
        require(same(row, wanted), 'An unrelated/current/preexisting historical test changed: ' + name)
    owners = {name for name, row in actual.items() if FIXTURE in properties(row).get('FIXTURES_SETUP', [])}
    callers = {name for name, row in actual.items() if str(admission_program(profile)) in row.get('command', [])}
    consumers = {name for name, row in actual.items() if FIXTURE in properties(row).get('FIXTURES_REQUIRED', [])}
    require(owners == {SETUP} and callers == delegated | {SETUP} and consumers == delegated,
            'Only the explicit original family may consume or own the new receipt')
    for name in value['shared_current_checks'] + value['current_query_units']:
        props = properties(actual[name])
        require(FIXTURE not in props.get('FIXTURES_REQUIRED', [])
                and not LABELS.intersection(props.get('LABELS', [])), 'Shared current binaries cannot become historical: ' + name)
    return {'profile': profile, 'historical_comparisons': len(value['comparison_tests']),
        'exclusive_historical_source_owners': len(value['historical_source_owners']),
        'shared_current_source_owners': len(value['current_shared_source_owners']),
        'protected_rows': len(before) - len(changed_names(profile)),
        'shared_current_checks': len(value['shared_current_checks']), 'runtime_parity_claimed': False}


def restore_parent_inventory(document, build, profile):
    """Validate all new changes before earlier immutable guards see their parent view."""
    validate_registration(document, build, profile)
    from historical_inherited_business_routing import restore_parent_inventory as restore_inherited_parent
    document = restore_inherited_parent(document, build, profile)
    from historical_sql_query_routing import restore_parent_inventory as restore_sql_query_parent
    document = restore_sql_query_parent(document, build, profile)
    parent = inventory(parent_inventory(profile))
    changed = changed_names(profile)
    result = copy.deepcopy(document)
    for index, row in enumerate(result['tests']):
        if row['name'] in changed:
            result['tests'][index] = copy.deepcopy(parent[row['name']])
    additions = {SETUP} | {PREFIX + mode + '_' + kind for mode in ['ordinary', 'optimized']
                           for kind in ['registration', 'controls']}
    result['tests'] = [row for row in result['tests'] if row['name'] not in additions]
    return result


def emit_cmake(profile):
    value = profile_spec(profile)
    for variable, names in [
            ('teaql_query_historical_targets', value['historical_only_targets']),
            ('teaql_query_historical_tests', sorted(set(value['comparison_tests']) | set(value['historical_source_owners']))),
            ('teaql_query_shared_guards', sorted(value['current_shared_source_owners']))]:
        require(all(type(name) is str and name.replace('_', '').isalnum() for name in names),
                'Only exact project-owned identifiers may enter CMake lists')
        print('set(' + variable + '\n    ' + '\n    '.join(names) + '\n)')
    for name, witness in value.get('additional_comparison_witnesses', {}).items():
        require(name in ['runtime_id_model_rust_parity', 'sqlite_decoding_rust_parity']
                and witness['original_check'] == 'profile_public_cli_source_rust_parity',
                'Only complete previously executed debug-profile comparison witnesses are approved')
        print('set(teaql_query_witness_' + name + ' ' + witness['original_check'] + ')')


def verify_guard(profile, name):
    require(name in profile_spec(profile)['current_shared_source_owners'], 'Unknown shared source owner')
    # This owner verifies current input and registration identities. The original
    # guard's separately executed source version stays in the immutable receipt.
    from historical_query_current_bindings import validate_current_binding
    return validate_current_binding(profile, name)


def controls(document, build, profile):
    spec = profile_spec(profile)
    validate_registration(document, build, profile)
    target = spec['comparison_tests'][0]
    current = spec['shared_current_checks'][0]
    shared = next(iter(spec['current_shared_source_owners']))
    rejected = 0
    for kind in ['missing', 'duplicate', 'command', 'fixture', 'labels', 'disabled', 'skip',
                 'owner', 'unrelated', 'current', 'shared_guard', 'shared_fixture']:
        bad = copy.deepcopy(document)
        rows = inventory(bad)
        def prop(row, key, value):
            row['properties'] = [entry for entry in row['properties'] if entry['name'] != key] + [
                {'name': key, 'value': value}]
        if kind == 'missing': bad['tests'].remove(rows[target])
        elif kind == 'duplicate': bad['tests'].append(copy.deepcopy(rows[target]))
        elif kind == 'command': rows[target]['command'].append('--invented')
        elif kind == 'fixture': prop(rows[target], 'FIXTURES_REQUIRED', [])
        elif kind == 'labels': prop(rows[target], 'LABELS', ['migration_8_2_0'])
        elif kind == 'disabled': prop(rows[target], 'DISABLED', True)
        elif kind == 'skip': prop(rows[target], 'SKIP_RETURN_CODE', 0)
        elif kind == 'owner': bad['tests'].remove(rows[SETUP])
        elif kind == 'unrelated': prop(rows['runtime_entity_query_contracts'], 'TIMEOUT', 1)
        elif kind == 'current': rows[current]['command'] = rows[target]['command'][:]
        elif kind == 'shared_guard': rows[shared]['command'] = rows[target]['command'][:]
        else: prop(rows[shared], 'FIXTURES_SETUP', [])
        try:
            validate_registration(bad, build, profile)
        except (ValueError, KeyError, TypeError):
            rejected += 1
        else:
            raise ValueError('A historical/current role corruption was admitted: ' + kind)
    return rejected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', choices=['native', 'modules_native'], required=True)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument('--emit-cmake', action='store_true')
    group.add_argument('--guard')
    group.add_argument('--registration', action='store_true')
    group.add_argument('--controls', action='store_true')
    parser.add_argument('--build', type=Path)
    args = parser.parse_args()
    if args.emit_cmake:
        emit_cmake(args.profile)
        return
    if args.guard:
        print(json.dumps(verify_guard(args.profile, args.guard)))
        return
    require(args.build is not None, 'A registration check requires an actual build directory')
    document = strict_json(subprocess.check_output(['ctest', '--test-dir', str(args.build), '--show-only=json-v1'], text=True))
    result = validate_registration(document, args.build, args.profile)
    if args.controls:
        result['corruptions_rejected'] = controls(document, args.build, args.profile)
    print(json.dumps(result))


if __name__ == '__main__':
    main()
