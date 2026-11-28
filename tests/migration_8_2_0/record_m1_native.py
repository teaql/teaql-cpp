"""Build and execute the current M1 foundation selection without repeating other profiles."""
import gzip
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import xml.etree.ElementTree as ET
import m1_exit_inputs as c
from historical_inmemory import fixture_closure
from historical_logging_contract import validate_executed_commands

TARGETS = [
    'teaql_id_admission_8_2_0_tests', 'teaql_entity_creation_8_2_0_tests',
    'teaql_scalar_admission_8_2_0_tests', 'teaql_context_roots_8_2_0_tests',
    'teaql_binary_8_2_0_tests', 'teaql_entity_json_traversal_8_2_0_tests',
    'teaql_model_json_8_2_0_tests', 'teaql_request_tree_8_2_0_tests',
    'teaql_request_tree_8_2_0_probe', 'teaql_query_request_8_2_0_tests',
    'teaql_query_request_8_2_0_probe', 'teaql_joined_inheritance_8_2_0_tests',
    'teaql_entity_query_tests', 'teaql_context_id_8_2_0_probe',
    'teaql_query_provenance_8_2_0_probe', 'teaql_query_provenance_lifetime_8_2_0_tests',
    'teaql_rollup_navigation_8_2_0_probe', 'teaql_rollup_navigation_lifetime_8_2_0_tests',
    'teaql_rollup_navigation_sqlite_8_2_0_tests', 'teaql_query_debug_tests', 'teaql_query_keys_tests',
]
PREFIXES = ['migration_8_2_0_' + name for name in [
    'model_json_', 'request_tree_', 'query_request_', 'context_id_',
    'query_provenance_', 'rollup_navigation_',
]]


def main():
    build = c.ROOT / 'build_native_current'
    stem = c.BASE / 'm1_current_native'
    c.require(not stem.with_suffix('.json').exists(), 'Completed M1 receipts are immutable')
    parent = c.strict_json(c.PARENT.read_text())
    production = {name: c.digest(c.ROOT / name) for name in parent['production_sha256']}
    changed = sorted(name for name, sha in production.items() if sha != parent['production_sha256'][name])
    c.require(changed == ['teaql_runtime/include/teaql/runtime/entity_query.hpp'],
              'Unexpected production changes during M1 admission work')
    names = {name for name in parent['acceptance_sha256'] if name.endswith(
        ('.py', '.cpp', '.hpp', '.rs', '.cmake', '/CMakeLists.txt'))}
    names.update(str(path.relative_to(c.ROOT)) for path in (c.ROOT / 'tests/migration_8_2_0').glob('*.py'))
    names.update(['tests/parity/context_id_8_2_0_probe.cpp', 'tests/parity/context_id_8_2_0_original.rs',
                  'tests/parity/context_id_corpus_8_2_0.json'])
    inputs = {name: c.digest(c.ROOT / name) for name in sorted(names)}
    environment = dict(os.environ, PYTHONDONTWRITEBYTECODE='1', TEAQL_LOG_ENDPOINT='off')
    space = shutil.disk_usage(c.ROOT)
    preflight = {'free_bytes': space.free, 'effective_build_directory': str(build.resolve()),
                 'environment': {key: environment.get(key) for key in
                    ['CC', 'CXX', 'CMAKE_BUILD_PARALLEL_LEVEL', 'CARGO_TARGET_DIR', 'TMPDIR']}}
    command = ['cmake', '--build', '--preset', 'native', '--parallel', '4', '--target', *TARGETS]
    build_log = stem.with_name(stem.name + '_build.log')
    with build_log.open('w') as output:
        result = subprocess.run(command, cwd=c.ROOT, env=environment,
                                stdout=output, stderr=subprocess.STDOUT)
    c.require(result.returncode == 0, 'M1 native build failed: ' + str(build_log))
    raw = subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'])
    inventory = c.strict_json(raw.decode())
    tests = {row['name']: row for row in inventory['tests']}
    selected = sorted(name for name, row in tests.items() if
        (row.get('command') and Path(row['command'][0]).name in TARGETS) or
        any(name.startswith(prefix) for prefix in PREFIXES))
    c.require(len(selected) >= 130, 'The current complete foundation selection is missing')
    closure = fixture_closure(inventory, selected)
    c.require(all(tests[name].get('command') for name in closure), 'A selected command is absent after linking')
    binaries = {str((build / target).relative_to(c.ROOT)): c.digest(build / target) for target in TARGETS}
    inventory_path = stem.with_name(stem.name + '_inventory.json.gz')
    inventory_path.write_bytes(gzip.compress(raw, mtime=0))
    junit = stem.with_name(stem.name + '_results.xml')
    log = stem.with_name(stem.name + '_tests.log')
    test_command = ['ctest', '--test-dir', str(build), '-R',
                    '^(' + '|'.join(re.escape(name) for name in selected) + ')$',
                    '--parallel', '4', '--output-on-failure', '--output-junit', str(junit)]
    with log.open('w') as output:
        result = subprocess.run(test_command, cwd=c.ROOT, env=environment,
                                stdout=output, stderr=subprocess.STDOUT)
    executed = stem.with_name(stem.name + '_LastTest.log')
    shutil.copyfile(build / 'Testing/Temporary/LastTest.log', executed)
    report = {'schema': 'teaql.cpp.m1_current_native.v1', 'profile': 'native',
              'preflight': preflight, 'build_command': command, 'build_exit_code': 0,
              'test_command': test_command, 'test_exit_code': result.returncode,
              'selected': selected, 'fixture_closure': closure, 'binary_sha256': binaries,
              'production_sha256': production, 'acceptance_code_sha256': inputs,
              'production_changes': changed, 'parent_sha256': c.digest(c.PARENT),
              'whole_stage_complete': False, 'whole_migration_complete': False,
              'artifacts': {str(path.relative_to(c.ROOT)): c.digest(path)
                            for path in [build_log, inventory_path, junit, log, executed]}}
    stem.with_suffix('.json').write_text(json.dumps(report, indent=2) + '\n')
    c.require(result.returncode == 0, 'M1 native CTest failed: ' + str(log))
    rows = list(ET.parse(junit).iter('testcase'))
    c.require(sorted(row.get('name') for row in rows) == closure and all(not any(
        row.find(kind) is not None for kind in ['failure', 'error', 'skipped']) for row in rows),
        'Execute the complete M1 selected closure without skips')
    validate_executed_commands(executed.read_text(), [tests[name]['command'] for name in closure])
    c.require(all(c.digest(c.ROOT / name) == sha for name, sha in (production | inputs).items()),
              'Source changed while qualifying M1 native foundations')
    c.require(all(c.digest(c.ROOT / name) == sha for name, sha in binaries.items()),
              'A qualified M1 executable changed during execution')
    print(json.dumps({'profile': 'native', 'passed': len(closure), 'binaries': len(binaries)}))


if __name__ == '__main__':
    main()
