"""Qualify the complete passed original module profile and its retained actual reads."""
import argparse
import ast
import gzip
import hashlib
import json
from pathlib import Path

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_query_complete_family import canonical as complete_family
from historical_query_source_objects import CPP, RUST, hashes
from historical_query_supplement_contract import template
from historical_logging_contract import validate_executed_commands
import historical_logging as original
import historical_query_complete_module_replay as collector

EVIDENCE = BASE / 'historical_query_complete_original_modules_native'
REPORT_SHA256 = 'ac684e7f96407329c645ebe1a42f8f1f4c959a016bfcd35e749496583b40c90f'
NATIVE_ONLY_ADAPTER = 'scripts/relation_analysis_cli_source_binding_5_0_6.py'


def report():
    require(digest(EVIDENCE / 'report.json') == REPORT_SHA256,
            'Preserve the actual collector outcome and complete original frontend')
    return strict_json((EVIDENCE / 'report.json').read_text())


def validate(value, selected_test=None):
    expected = report()
    from stream_capture_decision_contract import same
    require(type(value) is dict and same(value, expected), 'The complete retained module execution differs')
    require(value['status'] == 'failed' and type(value['exit_code']) is int and value['exit_code'] == 1
            and value['error'] == 'Location adapters must actually execute',
            'Do not relabel the collector post-validation failure')
    require(value['cpp_commit'] == CPP and value['runtime_commit'] == RUST
            and value['generator_commit'] == original.GENERATOR
            and value['production_source_sha256'] == original.expected_sources(),
            'Keep the exact original C++/Rust/generator ownership')
    require(all(value[key] is True for key in ['production_sources_unchanged', 'checkpoint_clean',
        'nested_repositories_absent', 'worktree_removed', 'owned_directory_removed'])
        and not Path(value['owned_directory']).exists(), 'Original integrity or owned cleanup is incomplete')
    specification = next(row for row in complete_family()['profiles'] if row['preset'] == 'modules_native')
    require(value['complete_family'] == complete_family() and len(specification['targets']) == 203
            and len(specification['fixture_closure']) == 296, 'Keep every declared original module consumer')
    if selected_test is not None:
        require(type(selected_test) is str and selected_test in specification['fixture_closure'],
                'Unknown or unexecuted original module query check')
    original.validate_profile(value['profile'], specification, EVIDENCE / 'modules_native')
    profile = value['profile']
    inventory = strict_json(gzip.decompress((EVIDENCE / 'modules_native/complete_inventory.json.gz').read_bytes()).decode())
    rows = {row['name']: row for row in inventory['tests']}
    command_log = EVIDENCE / 'modules_native/original_LastTest.log'
    require(digest(command_log) == profile['executed_command_log_sha256'], 'The actual complete command log changed')
    validate_executed_commands(command_log.read_text(), [rows[name]['command'] for name in specification['fixture_closure']])
    require(value['runner_sha256'] == digest(EVIDENCE / 'historical_query_complete_module_replay.py'),
            'Preserve the exact executed collector source')
    for name, checksum in value['support_sha256'].items():
        require(digest(EVIDENCE / 'support' / name) == checksum, 'An executed support source changed: ' + name)
    inputs = value['retained_actual_input_audit_sha256']
    require(type(inputs) is dict and len(inputs) == 429 and 'sitecustomize.py' in inputs,
            'Keep the complete raw original-input audit')
    actual = {}
    for name, checksum in inputs.items():
        require(Path(name).name == name and digest(EVIDENCE / 'actual_input_audit' / name) == checksum,
                'The original input-audit artifact changed')
        if name.startswith('reads_') and name.endswith('.json'):
            for source, source_hash in strict_json((EVIDENCE / 'actual_input_audit' / name).read_text()).items():
                require(source not in actual or actual[source] == source_hash, 'An actual original input changed between processes')
                actual[source] = source_hash
    origin = Path(value['observer_environment']['TEAQL_HISTORICAL_ORIGIN'])
    checkout = Path(value['owned_directory']) / 'checkpoint'
    require(origin == ROOT and Path(value['observer_environment']['TEAQL_HISTORICAL_CHECKOUT']) == checkout,
            'Keep the recorded logical origin and isolated source domains')
    origins, checkouts, cpp_names, rust_names = {}, {}, set(), set()
    for name, checksum in actual.items():
        path = Path(name)
        require(path.is_absolute() and (path.is_relative_to(origin) or path.is_relative_to(checkout)),
                'An unknown original source domain was read')
        if path.is_relative_to(origin):
            relative = str(path.relative_to(origin))
            origins[relative] = checksum
        else:
            relative = str(path.relative_to(checkout))
            checkouts[relative] = checksum
        if relative.startswith('.reference/teaql-rs/'):
            rust_names.add(relative.removeprefix('.reference/teaql-rs/'))
        else:
            require(not relative.startswith('.reference/'), 'An undeclared original reference was read')
            cpp_names.add(relative)
    require(len(origins) == 2087 and len(checkouts) == 4705 and len(rust_names) == 610,
            'Preserve the complete actual origin/checkout/reference input closure')
    # The collector installed a superset shared with native preparation. This
    # one adapter has no selected module CLI consumer and must not be invented.
    missing = set(collector.LOCATION_SCRIPTS) - set(origins)
    require(missing == {NATIVE_ONLY_ADAPTER}, 'An actually required module location adapter was not observed')
    require(not any(any(Path(arg).name == Path(NATIVE_ONLY_ADAPTER).name
                        for arg in rows[name]['command']) for name in specification['fixture_closure']),
            'A selected module command requires the allegedly native-only adapter')
    require(all(name not in specification['fixture_closure'] for name in [
        'parity_relation_analysis_cli_source_contracts', 'relation_analysis_cli_source_rust_parity'])
        and all(name in next(row for row in complete_family()['profiles'] if row['preset'] == 'native')['fixture_closure']
                for name in ['parity_relation_analysis_cli_source_contracts', 'relation_analysis_cli_source_rust_parity']),
        'Keep the original native-only CLI responsibility in its actual frontend')
    read_view = value['original_read_view']
    cpp_names.update(read_view['inputs'])
    cpp = hashes(sorted(cpp_names))
    rust = hashes(sorted(rust_names), 'rust')
    for source_map in [origins, checkouts]:
        for name, checksum in source_map.items():
            expected_hash = rust[name.removeprefix('.reference/teaql-rs/')] if name.startswith('.reference/teaql-rs/') else cpp[name]
            require(checksum == expected_hash, 'An actual source differs from its immutable Git object: ' + name)
    mapping = {}
    for name, item in read_view['inputs'].items():
        require(item['sha256'] == cpp[name] and item['path'] == str(checkout / name),
                'The original file view must contain exact original bytes')
        mapping[str(origin / name)] = item['path']
    support = EVIDENCE / 'support/tests/migration_8_2_0'
    read_source = template(support / 'historical_query_read_view.py', '\n_teaql_original_path_open = pathlib.Path.open\n').replace('MAPPING', repr(mapping))
    require(read_source == read_view['source'] and hashlib.sha256(read_source.encode()).hexdigest() == read_view['source_sha256'],
            'The original read-only view changed behavior')
    auditor = template(support / 'historical_entity_runtime.py', 'import atexit, hashlib, json, os, pathlib, sys\n')
    location = value['main_file_location_adapter']
    entry = 'scripts/private_key_classifier_driver_provenance_5_0_6.py'
    location_source = template(support / 'historical_query_location.py', '\n_teaql_query_main_before = BEFORE\n')
    location_source = location_source.replace('BEFORE', repr(str(checkout / entry))).replace(
        'AFTER', repr(str(origin / entry))).replace('OUTPUT', repr(str(Path(value['owned_directory']) / 'audit')))
    require(location['adapter_sha256'] == hashlib.sha256(location_source.encode()).hexdigest()
            and location['source_sha256'] == cpp[entry], 'The original main-file location adapter differs')
    require((EVIDENCE / 'actual_input_audit/sitecustomize.py').read_text() == auditor + location_source + read_source,
            'The executed input-audit bootstrap has undeclared behavior')
    return {'schema': 'teaql.cpp.historical_query_complete_module_execution.v1',
        'original_module_checks': 296, 'original_module_targets': 203,
        'original_cpp_source_objects': len(cpp), 'original_rust_source_objects': len(rust),
        'collector_status_still_failed': True, 'passed_frontend_execution_qualified': True,
        'native_only_unused_adapter': NATIVE_ONLY_ADAPTER, 'current_runtime_acceptance': False,
        'whole_stage_complete': False, 'whole_goal_complete': False}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check-test')
    args = parser.parse_args()
    print(json.dumps(validate(report(), args.check_test), indent=2))
