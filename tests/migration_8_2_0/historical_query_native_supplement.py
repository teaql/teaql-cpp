"""Retain a failed original run and separately execute its location-bound obligations."""
import gzip
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

from historical_query_inputs import ROOT, BASE, require, strict_json, digest
import historical_query_family as family
import historical_logging as historical
import historical_entity_runtime as auditor

NAMES = [
    'explicit_save_scope_rust_parity',
    'graph_planner_complete_rows_rust_parity',
    'graph_planner_scopes_rust_parity',
    'graph_planner_upsert_scopes_rust_parity',
    'legacy_graph_intent_extended_rust_parity',
    'legacy_graph_intent_rust_parity',
    'resolved_id_set_intent_rust_parity',
]
ENTRY = 'scripts/custom_program_source_provenance_5_0_6.py'


def original_bytes(path):
    data = subprocess.check_output(['git', 'show', family.CPP + ':' + path], cwd=ROOT)
    require((ROOT / path).read_bytes() == data, 'Original source changed: ' + path)
    return hashlib.sha256(data).hexdigest()


def command_view(document, checkout):
    """Restore only checkout path prefixes for the original validator's root contract."""
    result = strict_json(json.dumps(document))
    prefix = str(checkout) + os.sep
    for row in result['tests']:
        if 'command' in row:
            row['command'] = [str(ROOT / arg[len(prefix):]) if arg.startswith(prefix) else arg
                              for arg in row['command']]
    return result


def main():
    evidence = BASE / 'historical_query_original_native_supplement'
    require(not evidence.exists(), 'Preserve supplemental original execution evidence')
    inventory_path = BASE / 'historical_query_original_native/native/complete_inventory.json.gz'
    document = strict_json(gzip.decompress(inventory_path.read_bytes()).decode())
    rows = {row['name']: row for row in document['tests']}
    require(len(rows) == len(document['tests']), 'Original CTest names must be unique')
    command = rows[NAMES[0]]['command']
    checkout = Path(command[1]).parents[2]
    require(checkout.is_dir() and historical.git(checkout, 'rev-parse', 'HEAD') == family.CPP,
            'Use the still-owned exact original checkout')
    specification = next(row for row in strict_json(family.OUTPUT.read_text())['profiles']
                         if row['preset'] == 'native')
    owners = {row['name']: {p['name']: p['value'] for p in row.get('properties', [])}
              for row in document['tests']}
    selected = sorted(name for name in specification['fixture_closure']
                      if 'custom_program_source' in owners[name].get('FIXTURES_REQUIRED', []))
    require(selected == NAMES, 'Preserve the complete failed source fixture consumer set')
    require(all(digest(checkout / name) == checksum for name, checksum in historical.expected_sources().items()),
            'The supplemental observers require unchanged original production')
    evidence.mkdir()
    (evidence / 'collector.py').write_bytes(Path(__file__).read_bytes())
    record = {'schema': 'teaql.cpp.historical_query_native_supplement.v1',
              'scope': 'Separate location correction and original observer execution; the full initial CTest failure remains',
              'cpp_commit': family.CPP, 'runtime_commit': historical.RUST,
              'generator_commit': historical.GENERATOR, 'collector_sha256': digest(Path(__file__)),
              'family_inventory_sha256': digest(family.OUTPUT), 'inventory_sha256': digest(inventory_path),
              'original_checkout': str(checkout), 'steps': [], 'binaries': {},
              'whole_stage_complete': False, 'whole_goal_complete': False, 'complete': False}
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_historical_query_supplement_') as temporary:
            owned = Path(temporary)
            record['owned_directory'] = str(owned)
            audit_directory, overrides = auditor.install_auditor(owned, checkout)
            environment = dict(os.environ, **overrides)
            environment['TEAQL_LOG_ENDPOINT'] = 'off'
            manifest_path = BASE / 'historical_query_original_input_copies/manifest.json'
            manifest = strict_json(manifest_path.read_text())
            mapping = {}
            for name, item in manifest['inputs'].items():
                original = subprocess.check_output(['git', 'show', family.CPP + ':' + name], cwd=ROOT)
                require(hashlib.sha256(original).hexdigest() == item['sha256']
                        and digest(ROOT / item['path']) == item['sha256'], 'An original input copy differs')
                mapping[str(ROOT / name)] = str(ROOT / item['path'])
            view_code = ('\nimport io\n_teaql_original_open = io.open\n_teaql_input_view = ' + repr(mapping) + '\n'
                         'def _teaql_read_original(file, mode="r", *args, **kwargs):\n'
                         '    selected = _teaql_input_view.get(str(file)) if isinstance(mode, str) and not any(c in mode for c in "wax+") else None\n'
                         '    return _teaql_original_open(selected if selected is not None else file, mode, *args, **kwargs)\n'
                         'io.open = _teaql_read_original\n')
            with (audit_directory / 'sitecustomize.py').open('a') as output:
                output.write(view_code)
            record['original_input_view'] = {'manifest_sha256': digest(manifest_path),
                'source': view_code, 'source_sha256': hashlib.sha256(view_code.encode()).hexdigest()}

            def run(argv, cwd, label):
                with (evidence / (label + '.stdout')).open('w') as output, (evidence / (label + '.stderr')).open('w') as error:
                    result = subprocess.run(argv, cwd=cwd, env=environment, stdout=output, stderr=error)
                step = {'label': label, 'argv': argv, 'working_directory': str(cwd), 'exit_code': result.returncode,
                        'stdout_sha256': digest(evidence / (label + '.stdout')),
                        'stderr_sha256': digest(evidence / (label + '.stderr'))}
                record['steps'].append(step)
                require(result.returncode == 0, 'Supplemental original command failed: ' + label)

            record['source_verifier_sha256'] = original_bytes(ENTRY)
            for name in NAMES:
                row = rows[name]
                argv = row['command']
                binary = Path(argv[argv.index('--cpp') + 1])
                require(binary.is_file() and binary.is_relative_to(checkout / 'build_native_current'),
                        'Execute the successfully linked original binary')
                before = digest(binary)
                run(argv, Path(owners[name]['WORKING_DIRECTORY']), name)
                require(digest(binary) == before, 'An original observer binary changed during execution')
                record['binaries'][binary.name] = {'sha256': before, 'bytes': binary.stat().st_size}
            run([sys.executable, '-B', str(ROOT / ENTRY), '--verify-only'], ROOT, 'original_source_guard')
            restored = command_view(document, checkout)
            view = evidence / 'original_root_command_view.json.gz'
            view.write_bytes(gzip.compress((json.dumps(restored) + '\n').encode(), mtime=0))
            record['command_view_sha256'] = digest(view)
            code = ('import gzip,json,sys; from pathlib import Path; '
                    'sys.path.insert(0, str(Path(sys.argv[1])/"scripts")); '
                    'from custom_program_source_provenance_5_0_6 import Validator; '
                    'root=Path(sys.argv[1]); registry=json.loads((root/"tests/parity/custom_program_source_contracts_5_0_6.json").read_text()); '
                    'document=json.loads(gzip.decompress(Path(sys.argv[2]).read_bytes())); '
                    'Validator(root,registry).load().validate().validate_commands(document); '
                    'print("Original source and complete registered command roles verified")')
            run([sys.executable, '-B', '-c', code, str(ROOT), str(view)], ROOT, 'original_command_guard')
            inputs = {}
            for path in sorted(audit_directory.glob('reads_*.json')):
                for source, checksum in strict_json(path.read_text()).items():
                    item = Path(source)
                    relative = item.relative_to(ROOT if item.is_relative_to(ROOT) else checkout)
                    require(digest(item) == checksum, 'A supplemental original input changed')
                    if relative.parts[0] != '.reference':
                        original = subprocess.check_output(['git', 'show', family.CPP + ':' + str(relative)], cwd=ROOT)
                        require(hashlib.sha256(original).hexdigest() == checksum,
                                'A supplemental reader consumed changed input: ' + str(relative))
                    inputs[str(relative)] = checksum
            require(inputs, 'Supplemental actual original reads must be recorded')
            record['audited_original_input_sha256'] = inputs
            record['production_sources_unchanged'] = all(digest(checkout / name) == checksum
                for name, checksum in historical.expected_sources().items())
            require(record['production_sources_unchanged'], 'Original production changed during the supplement')
            record['owned_bytes_removed'] = sum(path.stat().st_size for path in owned.rglob('*') if path.is_file())
        record['owned_directory_removed'] = not owned.exists()
        record['executed_original_observers'] = NAMES
        record['complete'] = record['owned_directory_removed']
    finally:
        (evidence / 'report.json').write_text(json.dumps(record, indent=2) + '\n')
    require(record['complete'], 'The separate original supplement is incomplete')
    print(json.dumps({'original_observers_passed': len(NAMES), 'source_and_command_guards_passed': True,
                      'original_full_run_relabelled': False}))


if __name__ == '__main__':
    main()
