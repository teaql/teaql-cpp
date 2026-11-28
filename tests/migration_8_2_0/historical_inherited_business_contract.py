"""Validate complete historical inherited execution, independently of current code."""
import argparse
import functools
import gzip
import hashlib
import json
from pathlib import Path
import re
import subprocess
import xml.etree.ElementTree as ET

import historical_logging as original
from historical_logging_contract import validate_executed_commands
from historical_inherited_business_replay import LOCATION_SCRIPTS, SUPPORT, location_source, specification
from historical_query_inputs import ROOT, require, strict_json, digest
from stream_capture_decision_contract import same

MARKERS = {
    'inherited_business_extensions_rust_parity':
        'Inherited business extensions: 450/450 exact adapted source/native outcomes',
    'inherited_business_governed_rust_parity':
        'Inherited Business-ID adapted creation parity: 60/60 observations match',
    'inherited_business_update_rust_parity':
        'Inherited Business-ID adapted updates/retries parity: 20/20 observations match',
}
CORPORA = [
    ('tests/parity/inherited_business_extensions_5_0_6_cases.json.gz', 450),
    ('tests/parity/inherited_business_governed_adapted_source_5_0_6_cases.json.gz', 60),
    ('tests/parity/inherited_business_update_adapted_source_5_0_6_cases.json.gz', 20),
]


@functools.lru_cache(maxsize=None)
def original_digest(name):
    return hashlib.sha256(subprocess.check_output(
        ['git', 'show', original.CPP + ':' + name], cwd=ROOT)).hexdigest()


def validate(value, profile, evidence, selected_test=None, *, origin_evidence=None, origin_root=ROOT):
    evidence = Path(evidence)
    origin_evidence = evidence if origin_evidence is None else Path(origin_evidence)
    origin_root = Path(origin_root)
    require(evidence.is_absolute() and origin_evidence.is_absolute() and origin_root.is_absolute(),
            'Use explicit physical and original evidence locations')
    require(evidence.is_dir() and not evidence.is_symlink()
            and not any(path.is_symlink() for path in evidence.rglob('*')),
            'Retained historical artifacts must be regular files, not symbolic aliases')
    expected = specification(profile)
    require(type(value) is dict
            and value.get('schema') == 'teaql.cpp.historical_inherited_business_original.v1'
            and value.get('complete') is True
            and value.get('cpp_commit') == original.CPP
            and value.get('runtime_commit') == original.RUST
            and value.get('generator_commit') == original.GENERATOR
            and value.get('specification') == expected
            and type(value.get('observations')) is int and value['observations'] == 530,
            'Keep the complete original inherited execution and its exact frontend')
    for key in ['production_sources_unchanged', 'checkpoint_clean',
                'nested_repositories_absent', 'worktree_removed', 'owned_directory_removed',
                'adapted_source_only']:
        require(value.get(key) is True, 'Historical integrity or cleanup is incomplete: ' + key)
    for key in ['untouched_producer_acceptance', 'current_runtime_acceptance',
                'whole_stage_complete', 'whole_goal_complete']:
        require(value.get(key) is False, 'Do not promote historical execution: ' + key)
    collector = ROOT / 'tests/migration_8_2_0/historical_inherited_business_replay.py'
    require(digest(collector) == value['collector_sha256'] == digest(evidence / 'collector.py')
            and value['support_sha256'] == {
                name: digest(ROOT / 'tests/migration_8_2_0' / name) for name in SUPPORT}
            and value['production_source_sha256'] == original.expected_sources(),
            'Preserve the collector, support and every original package source identity')
    owned = Path(value.get('owned_directory', ''))
    require(owned.is_absolute() and owned.parent == Path('/tmp')
            and re.fullmatch('teaql_historical_inherited_business_[a-zA-Z0-9_]+', owned.name)
            and not owned.exists(), 'The exclusively owned original checkout must be removed')
    actual_reads = value.get('actual_input_sha256')
    require(type(actual_reads) is dict and bool(actual_reads), 'Keep actual original input identities')
    checkout = owned / 'checkpoint'
    entry = 'scripts/inherited_business_driver_provenance_5_0_6.py'
    code = location_source(owned / 'audit', checkout, origin_root)
    require(same(value.get('location_adapter'), {
        'entry': entry, 'before': str(checkout / entry), 'after': str(origin_root / entry),
        'source_sha256': original_digest(entry), 'adapter_source': code,
        'adapter_sha256': hashlib.sha256(code.encode()).hexdigest(),
        'original_source_unchanged': True}), 'Keep the exact source-preserving location adaptation')
    locations = value.get('location_records')
    require(type(locations) is list and bool(locations)
            and all(type(row) is dict and same(row, {
                'module': row.get('module'), 'before': str(checkout / entry),
                'after': str(origin_root / entry), 'original_source_unchanged': True})
                and row.get('module') in ['__main__', 'inherited_business_driver_provenance_5_0_6']
                for row in locations), 'Retain the actual main/imported module location records')
    require('__main__' in {row['module'] for row in locations},
            'The original driver fixture must actually use its recorded script location')
    for name, checksum in actual_reads.items():
        require(type(name) is str and type(checksum) is str
                and re.fullmatch('[0-9a-f]{64}', checksum), 'Malformed original input identity')
        path = Path(name)
        require(path.is_absolute() and '..' not in path.parts, 'Use canonical original input paths')
        if path.is_relative_to(checkout):
            require(original_digest(str(path.relative_to(checkout))) == checksum,
                    'A consumed checkout input differs from its immutable Git source')
        else:
            require(path.is_relative_to(origin_root), 'An original input is outside its recorded roots')
            current = ROOT / path.relative_to(origin_root)
            require(current.is_file() and not current.is_symlink() and digest(current) == checksum,
                    'An origin-bound original input changed')
            relative = path.relative_to(origin_root)
            if relative.parts[0] == '.reference':
                commits = {'teaql-rs': original.RUST, 'teaql_code_gen': original.GENERATOR}
                require(len(relative.parts) > 2 and relative.parts[1] in commits,
                        'Only the two locked historical reference trees may supply source inputs')
                repository = ROOT / '.reference' / relative.parts[1]
                commit = commits[relative.parts[1]]
                body = subprocess.check_output([
                    'git', '-C', str(repository), 'show',
                    commit + ':' + str(Path(*relative.parts[2:]))])
                require(hashlib.sha256(body).hexdigest() == checksum,
                        'An actual historical reference input differs from its locked Git source')
            else:
                require(original_digest(str(relative)) == checksum,
                        'An origin-bound reader consumed current rather than original source')
    for name in LOCATION_SCRIPTS:
        require(actual_reads.get(str(origin_root / name)) == digest(ROOT / name) == original_digest(name),
                'The unchanged location adapter must actually execute')
    for name, count in CORPORA:
        path = ROOT / name
        corpus = strict_json(gzip.decompress(path.read_bytes()).decode())
        require(digest(path) == original_digest(name) and len(corpus['cases']) == count
                and corpus['baseline'] == original.RUST
                and corpus['generator_commit'] == original.GENERATOR,
                'Keep every complete original corpus, value and source boundary')
    data = value['profile']
    original.validate_profile(data, expected, evidence / profile)
    build = checkout / ('build_modules_native' if profile == 'modules_native' else 'build_native_current')
    selection = '^(' + '|'.join(re.escape(name) for name in expected['tests']) + ')$'
    require(data['commands'][2]['argv'] == [
        'ctest', '--test-dir', str(build), '-R', selection, '--parallel', '4',
        '--output-on-failure', '--output-junit', str(origin_evidence / profile / 'results.xml')],
        'Preserve the exact original test selection and output destination')
    require(type(data.get('disposable_build_file_bytes')) is int
            and data['disposable_build_file_bytes'] > 0,
            'Measure cleanup of the original build outputs')
    inventory = strict_json(gzip.decompress(
        (evidence / profile / 'complete_inventory.json.gz').read_bytes()).decode())
    rows = {row['name']: row for row in inventory['tests']}
    log = evidence / profile / 'original_LastTest.log'
    require(digest(log) == data['executed_command_log_sha256'], 'The actual original command log changed')
    validate_executed_commands(log.read_text(), [rows[name]['command'] for name in expected['fixture_closure']])
    cases = list(ET.parse(evidence / profile / 'results.xml').getroot().iter('testcase'))
    prefix = 'module_' if profile == 'modules_native' else ''
    by_name = {case.get('name'): case for case in cases}
    for name, marker in MARKERS.items():
        require(by_name[prefix + name].findtext('system-out', '').split('\n').count(marker) == 1,
                'Every complete original observer must actually compare all its outcomes')
    if selected_test is not None:
        require(type(selected_test) is str and selected_test in expected['fixture_closure'],
                'Unknown or unexecuted historical inherited check')
    return {'profile': profile, 'original_checks': len(expected['fixture_closure']),
            'historical_observations': 530, 'current_runtime_acceptance': False,
            'whole_stage_complete': False, 'whole_goal_complete': False}


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--profile', choices=['native', 'modules_native'], required=True)
    parser.add_argument('--evidence', type=Path, required=True)
    parser.add_argument('--check-test')
    args = parser.parse_args()
    evidence = args.evidence.resolve()
    print(json.dumps(validate(strict_json((evidence / 'report.json').read_text()),
                              args.profile, evidence, args.check_test)))


if __name__ == '__main__':
    main()
