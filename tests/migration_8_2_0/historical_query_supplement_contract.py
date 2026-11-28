"""Admit the complete separate original-location supplement without relabelling its parent run."""
import argparse
import ast
import gzip
import hashlib
import json
from pathlib import Path
import re

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
from historical_query_routing_preparation import inventory, properties
from historical_query_command_view import validate as validate_view
from historical_query_source_objects import CPP, RUST, hashes
from stream_capture_decision_contract import same

EVIDENCE = BASE / 'historical_query_original_native_location_supplement'
REPORT_SHA256 = 'ed3a0cb29261c68b70977ea8e908c7c062334bd06cd472897f8a5ad253ba90cd'
COLLECTOR_SHA256 = '2a24a169767a541e4861ada1927f34309e113f3b079b2f984511fe720bd70d5d'
READ_VIEW_SHA256 = 'de2c47d0253b272e64c7c423e14be505b09f997cd5c585eb22a606bc24fd0278'
FAMILY_SHA256 = 'cb1eab5629c380da203bc379281d6524664773c25a1312a928090b96345a18a3'
INVENTORY_SHA256 = '7a49afddbf71fa7387e76f3156f1b75e0aa119d00653ab145e254b2ed3cb43f5'
GENERATOR = '45e1572c4956ca963410d8ea436ead3c8857087a'
GUARDS = ['parity_custom_program_source_contracts', 'parity_composed_graph_cli_source_contracts',
          'parity_relation_analysis_cli_source_contracts', 'parity_business_id_lookup_cli_source_contracts']


def pinned_report(evidence=EVIDENCE):
    evidence = Path(evidence)
    require(evidence.resolve() == EVIDENCE.resolve(), 'Use the exact separately retained original supplement')
    path = evidence / 'report.json'
    require(digest(path) == REPORT_SHA256, 'The immutable original supplement report differs')
    return strict_json(path.read_text())


def template(path, prefix):
    values = [node.value for node in ast.walk(ast.parse(path.read_text()))
              if isinstance(node, ast.Constant) and type(node.value) is str and node.value.startswith(prefix)]
    require(len(values) == 1, 'The exact original location adapter template is required')
    return values[0]


def validate(value, evidence=EVIDENCE, selected_test=None):
    evidence = Path(evidence)
    expected = pinned_report(evidence)
    require(type(value) is dict and same(value, expected), 'Do not weaken or relabel the original supplement')
    require(value['schema'] == 'teaql.cpp.historical_query_location_supplement.v1'
            and value['complete'] is True and value['cpp_commit'] == CPP and value['runtime_commit'] == RUST
            and value['generator_commit'] == GENERATOR and value['owned_directory_removed'] is True
            and value['whole_stage_complete'] is False and value['whole_goal_complete'] is False,
            'A complete separate original execution is required')
    owned = Path(value['owned_directory'])
    require(owned.parent == Path('/tmp') and re.fullmatch('teaql_historical_query_locations_[a-zA-Z0-9_]+', owned.name)
            and not owned.exists(), 'The consumed original supplement directory must be removed')
    collector = evidence / 'collector.py'
    reader = evidence / 'read_view.py'
    require(digest(collector) == value['collector_sha256'] == COLLECTOR_SHA256
            and digest(reader) == value['read_view_sha256'] == READ_VIEW_SHA256,
            'The exact executed collector and original read-view source are required')
    family_path = BASE / 'historical_query_family_inventory.json'
    original_path = BASE / 'historical_query_original_native/native/complete_inventory.json.gz'
    require(digest(family_path) == value['family_inventory_sha256'] == FAMILY_SHA256
            and digest(original_path) == value['inventory_sha256'] == INVENTORY_SHA256,
            'The complete original family and actual registry are required')
    family = strict_json(family_path.read_text())
    profile = next(row for row in family['profiles'] if row['preset'] == 'native')
    document = strict_json(gzip.decompress(original_path.read_bytes()).decode())
    rows = inventory(document)
    checkout = Path(value['original_checkout'])
    require(checkout == Path(rows[GUARDS[0]]['command'][1]).parents[1], 'The original source checkout differs')
    fixtures = {name for guard in GUARDS for name in properties(rows[guard])['FIXTURES_SETUP']}
    selected = sorted(set(GUARDS) | {name for name in profile['fixture_closure']
        if fixtures.intersection(properties(rows[name]).get('FIXTURES_REQUIRED', []))})
    require(len(selected) == 21 and value['selected_tests'] == selected,
            'Keep the complete original selected guard/consumer closure')
    if selected_test is not None:
        require(type(selected_test) is str and selected_test in selected,
                'Unknown or unexecuted original supplemental check')
    build = owned / 'build'
    view_path = evidence / 'original_location_command_view.json.gz'
    require(digest(view_path) == value['command_view_sha256'], 'The complete original command view changed')
    viewed = strict_json(gzip.decompress(view_path.read_bytes()).decode())
    require(value['steps'] and value['steps'][0]['name'] == selected[0], 'The original ordered execution is required')
    origin = Path(value['steps'][0]['argv'][1]).parents[1]
    require(origin.is_absolute() and origin != checkout and origin != owned, 'An explicit archived logical origin is required')
    relocated = strict_json(json.dumps(viewed))
    for row in relocated['tests']:
        if 'command' in row:
            row['command'] = [str(ROOT) + argument[len(str(origin)):]
                if argument.startswith(str(origin) + '/') else argument for argument in row['command']]
    validate_view(document, relocated, checkout, build)
    viewed_rows = inventory(viewed)
    steps = value['steps']
    require(type(steps) is list and [step.get('name') for step in steps] == selected,
            'The complete ordered original supplemental execution is required')
    needed = {Path(rows[name]['command'][rows[name]['command'].index('--cpp') + 1]).name
              for name in selected if '--cpp' in rows[name]['command']}
    require(type(value['binaries']) is dict and set(value['binaries']) == needed and len(needed) == 8
            and all(type(item) is dict and set(item) == {'sha256', 'bytes'}
                    and type(item['bytes']) is int and item['bytes'] > 0
                    and type(item['sha256']) is str and re.fullmatch('[0-9a-f]{64}', item['sha256'])
                    for item in value['binaries'].values()), 'Every original supplemental binary needs its complete identity')
    for step in steps:
        name = step['name']
        require(step['original_argv'] == rows[name]['command'] and step['argv'] == viewed_rows[name]['command']
                and step['working_directory'] == str(build) and type(step['exit_code']) is int
                and step['exit_code'] == 0, 'An original supplemental command or outcome differs: ' + name)
        for suffix in ['stdout', 'stderr']:
            require(digest(evidence / (name + '.' + suffix)) == step[suffix + '_sha256'],
                    'An original supplemental observation changed: ' + name)
    mapping = value['read_view']['inputs']
    require(type(mapping) is dict and mapping and list(mapping) == sorted(mapping),
            'An explicit complete original input view is required')
    cpp_names, rust_names = set(mapping), set()
    audit = value['audited_inputs']
    require(type(audit) is dict and len(audit) == 4086, 'Complete actual original input auditing is required')
    for name in audit:
        path = Path(name)
        require(path.is_absolute() and path.is_relative_to(origin), 'An unknown supplemental source domain was read')
        relative = str(path.relative_to(origin))
        if relative.startswith('.reference/teaql-rs/'):
            rust_names.add(relative.removeprefix('.reference/teaql-rs/'))
        else:
            cpp_names.add(relative)
    cpp, rust = hashes(sorted(cpp_names)), hashes(sorted(rust_names), 'rust')
    require(len(cpp) == 4286 and len(rust) == 2, 'The complete original Git source dependency set differs')
    paths = {}
    for name, item in mapping.items():
        require(set(item) == {'path', 'sha256'} and item['path'] == str(owned / 'original_inputs' / name)
                and item['sha256'] == cpp[name], 'An original read-view source differs: ' + name)
        paths[str(origin / name)] = item['path']
    read_source = template(reader, '\n_teaql_original_path_open = pathlib.Path.open\n').replace('MAPPING', repr(paths))
    require(value['read_view']['source'] == read_source and value['read_view']['source_sha256'] ==
            hashlib.sha256(read_source.encode()).hexdigest(), 'The original read adapter changed behavior')
    for name, checksum in audit.items():
        relative = str(Path(name).relative_to(origin))
        original = rust[relative.removeprefix('.reference/teaql-rs/')] if relative.startswith('.reference/teaql-rs/') else cpp[relative]
        require(checksum == original, 'A recorded original dependency differs from its immutable source: ' + relative)
    adapter = template(collector, '\nimport gzip,subprocess\n').replace('VIEW', repr(str(origin / view_path.relative_to(ROOT)))).replace('BUILD', repr(str(build)))
    require(value['command_location_adapter']['source'] == adapter
            and value['command_location_adapter']['source_sha256'] == hashlib.sha256(adapter.encode()).hexdigest(),
            'The exact original command-location adapter changed')
    records = value['command_location_records']
    require(type(records) is list and len(records) == 7 and all(type(item) is dict
        and item.get('command') == ['ctest', '--test-dir', str(build), '--show-only=json-v1']
        and item.get('view_sha256') == hashlib.sha256(gzip.decompress(view_path.read_bytes())).hexdigest()
        for item in records), 'The complete actual original command-view consumption differs')
    require(type(value['owned_bytes_removed']) is int and value['owned_bytes_removed'] > 0,
            'The original supplemental artifact lifecycle must be measured')
    return {'separately_passed_checks': len(selected), 'original_cpp_source_objects': len(cpp),
            'original_rust_source_objects': len(rust), 'original_binaries': len(needed),
            'full_parent_original_run_admitted': False, 'current_runtime_acceptance': False,
            'whole_stage_complete': False, 'whole_goal_complete': False}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--record-directory', type=Path, default=EVIDENCE)
    parser.add_argument('--check-test')
    args = parser.parse_args()
    report = pinned_report(args.record_directory)
    print(json.dumps(validate(report, args.record_directory, args.check_test)))


if __name__ == '__main__':
    main()
