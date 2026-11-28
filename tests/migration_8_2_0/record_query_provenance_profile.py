"""Build affected targets to completion, then bind actual complete CTest execution."""
import argparse
import gzip
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import xml.etree.ElementTree as ET
import query_provenance_inputs as c
from historical_inmemory import fixture_closure
from historical_logging_contract import validate_executed_commands

TARGETS = {
    'native':['teaql_query_provenance_8_2_0_probe', 'teaql_query_provenance_lifetime_8_2_0_tests',
              'teaql_request_tree_8_2_0_tests', 'teaql_request_tree_8_2_0_probe',
              'teaql_query_debug_tests', 'teaql_query_keys_tests'],
    'sanitize':['teaql_query_provenance_8_2_0_probe', 'teaql_query_provenance_lifetime_8_2_0_tests',
                'teaql_request_tree_8_2_0_tests', 'teaql_query_keys_tests'],
    'modules_native':['teaql_query_provenance_lifetime_8_2_0_module_tests'],
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--profile', choices=TARGETS, required=True)
    args = parser.parse_args()
    profile = args.profile
    build = c.ROOT / {'native':'build_native_current','sanitize':'build_sanitize_current',
                      'modules_native':'build_modules_native'}[profile]
    stem = c.BASE / ('query_provenance_' + profile + '_qualified')
    c.require(not stem.with_suffix('.json').exists(), 'Completed profile receipts are immutable')
    parent = c.strict_json(c.PARENT.read_text())
    production = {name:c.digest(c.ROOT/name) for name in parent['production_sha256']}
    environment = dict(os.environ, PYTHONDONTWRITEBYTECODE='1')
    if profile == 'sanitize':
        environment.update(ASAN_OPTIONS='detect_leaks=0', UBSAN_OPTIONS='halt_on_error=1')
    command = ['cmake','--build','--preset',profile,'--parallel','4','--target',*TARGETS[profile]]
    build_log = stem.with_name(stem.name + '_build.log')
    with build_log.open('w') as output:
        result = subprocess.run(command,cwd=c.ROOT,env=environment,stdout=output,stderr=subprocess.STDOUT)
    c.require(result.returncode == 0, 'Affected build failed: ' + str(build_log))
    raw = subprocess.check_output(['ctest','--test-dir',str(build),'--show-only=json-v1'])
    inventory = c.strict_json(raw.decode())
    tests = {row['name']:row for row in inventory['tests']}
    selected = [name for name in tests if name.startswith('migration_8_2_0_query_provenance_')]
    if profile == 'native':
        selected += [name for name in tests if name.startswith('migration_8_2_0_request_tree_')]
        selected += ['query_debug_contracts','query_keys_contracts']
    elif profile == 'sanitize':
        selected += ['migration_8_2_0_request_tree_' + suffix for suffix in
                     ['operations','scopes','identities','tree','diagnostics','ownership','provenance','cache_keys']]
        selected += ['query_keys_contracts']
    else:
        selected = ['module_migration_8_2_0_query_provenance_lifetime']
    selected = sorted(selected)
    closure = fixture_closure(inventory,selected)
    c.require(all(tests[name].get('command') for name in closure), 'All selected commands must exist after linking')
    binaries = {str((build/('modules' if profile=='modules_native' else '')/target).relative_to(c.ROOT)):
                c.digest(build/('modules' if profile=='modules_native' else '')/target) for target in TARGETS[profile]}
    inventory_path = stem.with_name(stem.name + '_inventory.json.gz')
    inventory_path.write_bytes(gzip.compress(raw,mtime=0))
    junit = stem.with_name(stem.name + '_results.xml')
    log = stem.with_name(stem.name + '_tests.log')
    test_command = ['ctest','--test-dir',str(build),'-R','^('+'|'.join(re.escape(name) for name in selected)+')$',
                    '--parallel','4','--output-on-failure','--output-junit',str(junit)]
    with log.open('w') as output:
        result = subprocess.run(test_command,cwd=c.ROOT,env=environment,stdout=output,stderr=subprocess.STDOUT)
    executed = stem.with_name(stem.name + '_LastTest.log')
    shutil.copyfile(build/'Testing/Temporary/LastTest.log',executed)
    report = {'schema':'teaql.cpp.query_provenance_profile.v1','profile':profile,
              'build_command':command,'build_exit_code':0,'test_command':test_command,
              'test_exit_code':result.returncode,'selected':selected,'fixture_closure':closure,
              'binary_sha256':binaries,'production_sha256':production,
              'sanitizer_leak_scanning':False,'whole_stage_complete':False,
              'artifacts':{str(p.relative_to(c.ROOT)):c.digest(p) for p in [build_log,inventory_path,junit,log,executed]}}
    stem.with_suffix('.json').write_text(json.dumps(report,indent=2)+'\n')
    c.require(result.returncode == 0, 'Affected CTest failed: ' + str(log))
    rows = list(ET.parse(junit).iter('testcase'))
    c.require(sorted(row.get('name') for row in rows)==closure and all(not any(
        row.find(kind) is not None for kind in ['failure','error','skipped']) for row in rows),
        'Execute the complete selected closure without skips')
    validate_executed_commands(executed.read_text(),[tests[name]['command'] for name in closure])
    c.require(all(c.digest(c.ROOT/name)==sha for name,sha in production.items()), 'Source changed while testing')
    print(json.dumps({'profile':profile,'passed':len(closure),'binaries':len(binaries)}))


if __name__ == '__main__':
    main()
