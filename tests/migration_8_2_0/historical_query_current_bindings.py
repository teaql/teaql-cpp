"""Current source identity and fixture obligations, separate from old runtime results."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_query_complete_routing_preparation import inventory, properties
from module_factory_sources import predecessor_sources, validate_package_cmake, validate_publication_cmake, validate_move_acceptance, ACCEPTANCE
from query_metadata_observer_sources import current_sources
from historical_sql_query_routing import TRANSFORMS, validate_source_transition, validate_acceptance_transition
import historical_query_active_routing as routing
from inherited_graph_diagnostic_sources import OWNERS as DIAGNOSTIC_OWNERS, validate_source as validate_diagnostic_source, validate_guard_source

from statistical_fixture_sources import FIXTURE as STATISTICAL_FIXTURE, validate_source as validate_statistical_fixture, validate_guard as validate_statistical_guard

from isolated_test_registration import OBSERVER_CMAKE, validate_observer_source, validate_observer_guard

PINS = BASE / 'historical_query_current_binding_inputs.json'
PINS_SHA256 = '46b7129edce9b136d5f32416fb3c69f5c22c8fd520522e09793a10f56ca0ff10'


def pinned_inputs():
    validate_observer_guard(Path(__file__).read_bytes())
    require(digest(PINS) == PINS_SHA256, 'The qualified current source binding manifest changed')
    data = strict_json(PINS.read_text())
    require(data['production_sha256'] == predecessor_sources(), 'Preserve every qualified predecessor source')
    data['production_sha256'] = current_sources()
    for name, checksum in data['acceptance_sha256'].items():
        path = ROOT / name
        require(path.is_file() and not path.is_symlink(), 'A current acceptance input is missing or aliased')
        if name in TRANSFORMS:
            validate_source_transition(name, path.read_bytes(), checksum)
            data['acceptance_sha256'][name] = digest(path)
        elif name == 'CMakeLists.txt':
            validate_package_cmake(path.read_bytes(), checksum)
            data['acceptance_sha256'][name] = digest(path)
        elif name == 'teaql_runtime/CMakeLists.txt':
            validate_publication_cmake(path.read_bytes(), checksum)
            data['acceptance_sha256'][name] = digest(path)
        elif name in ACCEPTANCE:
            validate_acceptance_transition(name, path.read_bytes(), checksum)
            data['acceptance_sha256'][name] = digest(path)
        elif name in DIAGNOSTIC_OWNERS:
            validate_diagnostic_source(name, path.read_bytes(), checksum)
            data["acceptance_sha256"][name] = digest(path)
        elif name == STATISTICAL_FIXTURE:
            validate_statistical_fixture(path.read_bytes(), checksum)
            data["acceptance_sha256"][name] = digest(path)
        elif name == OBSERVER_CMAKE:
            validate_observer_source(path.read_bytes(), checksum)
            data["acceptance_sha256"][name] = digest(path)
        else:
            require(digest(path) == checksum,
                    'A qualified current observer, declaration or registration input changed: ' + name)
    require(data['runtime_commit'] == 'ebbc6c3ef3f241e4f35f4db997944fe31853cc51'
            and data['historical_query_role_sha256'] == routing.CONTRACT_SHA256,
            'Keep active and original source roles distinct')
    return data


def validate_fixture_edges(document, profile, name):
    value = routing.profile_spec(profile)
    require(name in value['current_shared_source_owners'], 'Only declared shared source owners are current')
    before = inventory(routing.parent_inventory(profile))
    actual = inventory(document)
    groups = properties(before[name]).get('FIXTURES_SETUP', [])
    require(groups, 'A shared source guard needs its original fixture responsibility')
    delegated = set(value['comparison_tests']) | set(value['historical_source_owners'])
    for group in groups:
        expected = {key for key, row in before.items()
                    if group in properties(row).get('FIXTURES_REQUIRED', [])} - delegated
        consumers = {key for key, row in actual.items()
                     if group in properties(row).get('FIXTURES_REQUIRED', [])}
        owners = {key for key, row in actual.items()
                  if group in properties(row).get('FIXTURES_SETUP', [])}
        require(consumers == expected and owners == {name},
                'Preserve every remaining current fixture consumer and its unique owner: ' + group)
    return groups


def validate_current_binding(profile, name):
    require(profile in ['native', 'modules_native'], 'Explicit supported frontend required')
    require(name in routing.profile_spec(profile)['current_shared_source_owners'], 'Unknown current source owner')
    pins = pinned_inputs()
    build = ROOT / ('build_native_current' if profile == 'native' else 'build_modules_native')
    document = strict_json(subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'], text=True))
    registration = routing.validate_registration(document, build, profile)
    groups = validate_fixture_edges(document, profile, name)
    if name == 'module_source_contract_bindings':
        # The immutable 5.0.6 manifest remains historical evidence. Current
        # canonical bodies and explicit baseline-aware registrations are checked
        # independently of a populated header build tree.
        subprocess.run([sys.executable, '-B', str(ROOT / 'scripts/verify_module_consumers.py'),
                        '--build-dir', str(build)], check=True)
    return {'guard': name, 'profile': profile, 'fixture_groups': groups,
        'production_inputs': len(pins['production_sha256']),
        'current_acceptance_inputs': len(pins['acceptance_sha256']),
        'protected_registration_rows': registration['protected_rows'],
        'scope': 'Current source and registration identity; runtime execution is qualified separately',
        'historical_results_used_as_current_runtime_acceptance': False,
        'whole_stage_complete': False, 'whole_goal_complete': False}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', choices=['native', 'modules_native'], required=True)
    parser.add_argument('--guard', required=True)
    args = parser.parse_args()
    print(json.dumps(validate_current_binding(args.profile, args.guard)))
