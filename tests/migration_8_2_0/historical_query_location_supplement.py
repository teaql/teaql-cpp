"""Replay location-bound original guards and their complete selected consumer closure."""
import gzip
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
import historical_logging as original
import historical_entity_runtime as audit
import historical_query_read_view as read_view

GUARDS = ['parity_custom_program_source_contracts', 'parity_composed_graph_cli_source_contracts',
          'parity_relation_analysis_cli_source_contracts', 'parity_business_id_lookup_cli_source_contracts']


def properties(row):
    return {p['name']: p['value'] for p in row.get('properties', [])}


def map_argument(argument, checkout, old_build, build):
    if argument == str(old_build) or argument.startswith(str(old_build) + os.sep):
        return str(build) + argument[len(str(old_build)):]
    if argument.startswith(str(checkout) + os.sep):
        return str(ROOT) + argument[len(str(checkout)):]
    return argument


def main():
    evidence = BASE / 'historical_query_original_native_location_supplement'
    require(not evidence.exists(), 'Preserve the original location supplement')
    inventory_path = BASE / 'historical_query_original_native/native/complete_inventory.json.gz'
    document = strict_json(gzip.decompress(inventory_path.read_bytes()).decode())
    rows = {row['name']: row for row in document['tests']}
    family_path = BASE / 'historical_query_family_inventory.json'
    family = strict_json(family_path.read_text())
    specification = next(row for row in family['profiles'] if row['preset'] == 'native')
    groups = {group for name in GUARDS for group in properties(rows[name])['FIXTURES_SETUP']}
    selected = sorted(set(GUARDS) | {name for name in specification['fixture_closure']
        if groups.intersection(properties(rows[name]).get('FIXTURES_REQUIRED', []))})
    checkout = Path(rows[GUARDS[0]]['command'][1]).parents[1]
    old_build = checkout / 'build_native_current'
    require(checkout.is_dir() and original.git(checkout, 'rev-parse', 'HEAD') == original.CPP,
            'Capture already-linked original observers before their owned cleanup')
    require(all(digest(checkout / name) == checksum for name, checksum in original.expected_sources().items()),
            'The complete original production source must be unchanged')
    evidence.mkdir()
    (evidence / 'collector.py').write_bytes(Path(__file__).read_bytes())
    (evidence / 'read_view.py').write_bytes(Path(read_view.__file__).read_bytes())
    record = {'schema': 'teaql.cpp.historical_query_location_supplement.v1', 'complete': False,
        'cpp_commit': original.CPP, 'runtime_commit': original.RUST, 'generator_commit': original.GENERATOR,
        'collector_sha256': digest(Path(__file__)), 'read_view_sha256': digest(Path(read_view.__file__)),
        'inventory_sha256': digest(inventory_path), 'family_inventory_sha256': digest(family_path),
        'original_checkout': str(checkout), 'selected_tests': selected, 'steps': [], 'binaries': {},
        'scope': 'Separately executed original guards and consumers with explicit file/command locations; failed full CTest remains unchanged',
        'whole_stage_complete': False, 'whole_goal_complete': False}
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_historical_query_locations_') as temporary:
            owned = Path(temporary)
            record['owned_directory'] = str(owned)
            build = owned / 'build'
            build.mkdir()
            needed = {Path(row['command'][row['command'].index('--cpp') + 1])
                      for name, row in rows.items() if name in selected and '--cpp' in row.get('command', [])}
            for path in sorted(needed):
                require(path.is_file() and path.is_relative_to(old_build), 'An original observer binary is missing')
                before = digest(path)
                destination = build / path.name
                shutil.copyfile(path, destination)
                destination.chmod(path.stat().st_mode)
                require(digest(destination) == before == digest(path), 'Original binary copying changed bytes')
                record['binaries'][path.name] = {'sha256': before, 'bytes': path.stat().st_size}
            files = {}
            for name in original.git(checkout, 'ls-files').splitlines():
                source = checkout / name
                current = ROOT / name
                if not source.is_file():
                    continue
                checksum = digest(source)
                if not current.is_file() or digest(current) != checksum:
                    destination = owned / 'original_inputs' / name
                    destination.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(source, destination)
                    require(digest(destination) == checksum, 'An original source copy changed bytes')
                    files[name] = {'path': str(destination), 'sha256': checksum}
            directory, overrides = audit.install_auditor(owned, checkout)
            record['read_view'] = read_view.install(directory, ROOT, files)
            normalized = strict_json(json.dumps(document))
            for row in normalized['tests']:
                if 'command' in row:
                    row['command'] = [map_argument(arg, checkout, old_build, build) for arg in row['command']]
            command_view = evidence / 'original_location_command_view.json.gz'
            command_view.write_bytes(gzip.compress((json.dumps(normalized) + '\n').encode(), mtime=0))
            record['command_view_sha256'] = digest(command_view)
            code = '''
import gzip,subprocess
_teaql_query_original_check_output = subprocess.check_output
_teaql_query_command_view = VIEW
_teaql_query_command_build = BUILD
def _teaql_query_original_commands(command, *args, **kwargs):
    if command == ['ctest', '--test-dir', _teaql_query_command_build, '--show-only=json-v1']:
        data = gzip.decompress(pathlib.Path(_teaql_query_command_view).read_bytes())
        target = pathlib.Path(os.environ['TEAQL_HISTORICAL_AUDIT']) / ('command_view_' + str(os.getpid()) + '.json')
        target.write_text(json.dumps({'command': command, 'view_sha256': hashlib.sha256(data).hexdigest()}))
        return data.decode() if kwargs.get('text') or kwargs.get('universal_newlines') or kwargs.get('encoding') else data
    return _teaql_query_original_check_output(command, *args, **kwargs)
subprocess.check_output = _teaql_query_original_commands
'''.replace('VIEW', repr(str(command_view))).replace('BUILD', repr(str(build)))
            with (directory / 'sitecustomize.py').open('a') as output:
                output.write(code)
            record['command_location_adapter'] = {'source': code, 'source_sha256': hashlib.sha256(code.encode()).hexdigest()}
            environment = dict(os.environ, **overrides, TEAQL_LOG_ENDPOINT='off')
            for name in selected:
                argv = [map_argument(arg, checkout, old_build, build) for arg in rows[name]['command']]
                with (evidence / (name + '.stdout')).open('w') as output, (evidence / (name + '.stderr')).open('w') as error:
                    result = subprocess.run(argv, cwd=build, env=environment, stdout=output, stderr=error)
                record['steps'].append({'name': name, 'original_argv': rows[name]['command'], 'argv': argv,
                    'working_directory': str(build), 'exit_code': result.returncode,
                    'stdout_sha256': digest(evidence / (name + '.stdout')),
                    'stderr_sha256': digest(evidence / (name + '.stderr'))})
                (evidence / 'progress.json').write_text(json.dumps({'steps': record['steps']}, indent=2) + '\n')
            record['audited_inputs'] = {}
            for path in sorted(directory.glob('reads_*.json')):
                for name, checksum in strict_json(path.read_text()).items():
                    require(digest(Path(name)) == checksum, 'An actual original input changed')
                    record['audited_inputs'][name] = checksum
            record['command_location_records'] = [strict_json(path.read_text()) for path in sorted(directory.glob('command_view_*.json'))]
            require(record['command_location_records'], 'The explicit command view was never consumed')
            require(all(digest(build / name) == item['sha256'] for name, item in record['binaries'].items()),
                    'An original binary changed during the supplement')
            record['owned_bytes_removed'] = sum(path.stat().st_size for path in owned.rglob('*')
                if path.is_file() and not path.is_symlink())
        record['owned_directory_removed'] = not owned.exists()
        record['complete'] = record['owned_directory_removed'] and len(record['steps']) == len(selected) and all(
            step['exit_code'] == 0 for step in record['steps'])
    finally:
        (evidence / 'report.json').write_text(json.dumps(record, indent=2) + '\n')
    require(record['complete'], 'The complete location-bound supplement has failures')
    print(json.dumps({'separately_passed': len(selected), 'original_full_run_relabelled': False}))


if __name__ == '__main__':
    main()
