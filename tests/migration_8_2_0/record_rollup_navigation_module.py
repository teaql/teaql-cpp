"""Qualify only exports/import use while retaining all native function bytes."""
import base64
import gzip
import hashlib
import json
import os
from pathlib import Path
import shutil
import shlex
import subprocess
import xml.etree.ElementTree as ET
import rollup_navigation_module_inputs as c
from historical_logging_contract import validate_executed_commands


def production():
    snapshot = c.strict_json(c.PARENT.read_text())
    parent = snapshot['production_sha256']
    actual = {name:c.digest(c.ROOT/name) for name in parent}
    changed = [name for name in parent if parent[name]!=actual[name]]
    c.require(changed==['teaql_core/src/lib.cppm'], 'Only the module interface may change production')
    captured = c.strict_json(c.PREIMAGES.read_text())
    c.require(captured['parent_sha256']==c.digest(c.PARENT), 'Module parent preimage differs')
    preimage = captured['inputs']['teaql_core/src/lib.cppm']
    before = gzip.decompress(base64.b64decode(preimage['gzip_base64'],validate=True)).decode()
    c.require(hashlib.sha256(before.encode()).hexdigest()==preimage['sha256']==parent['teaql_core/src/lib.cppm'],
              'The original module interface preimage differs')
    consumer = 'teaql_core/tests/rollup_navigation_lifetime_8_2_0_tests.cpp'
    c.require(c.digest(c.ROOT/consumer)==snapshot['acceptance_sha256'][consumer], 'The importing consumer body must remain frozen')
    expected = before.replace('using ::teaql::request::attach_facets;',
        'using ::teaql::request::attach_facets;\nusing ::teaql::request::clear_rollup_navigation;')
    expected = expected.replace('using ::teaql::request::required_value;',
        'using ::teaql::request::required_value;\nusing ::teaql::request::rollup_navigation_membership;')
    c.require((c.ROOT/'teaql_core/src/lib.cppm').read_text()==expected, 'Only the two specified export declarations are allowed')
    return actual


def main():
    sources = production()
    report_path = c.BASE/'rollup_navigation_module_run.json'
    c.require(not report_path.exists(), 'Module execution receipts are immutable')
    target = 'teaql_rollup_navigation_lifetime_8_2_0_module_tests'
    build = c.ROOT/'build_modules_native'
    command = ['cmake','--build','--preset','modules_native','--parallel','4','--target',target]
    log = c.BASE/'rollup_navigation_module_build.log'
    with log.open('w') as output:
        result = subprocess.run(command,cwd=c.ROOT,stdout=output,stderr=subprocess.STDOUT)
    c.require(result.returncode==0, 'Module compilation/linking failed')
    binary = build/'modules'/target
    identity = c.digest(binary)
    compilation = c.strict_json((build/'compile_commands.json').read_text())
    bindings = [row for row in compilation if row['file']==str(c.ROOT/'teaql_core/tests/rollup_navigation_lifetime_8_2_0_tests.cpp')
                and '-DTEAQL_NAVIGATION_MODULE=1' in shlex.split(row['command'])]
    c.require(len(bindings)==1 and 'modules/CMakeFiles/'+target+'.dir/' in bindings[0]['command'],
              'The actual compiler must select the import prelude of the frozen consumer')
    compile_binding = c.BASE/'rollup_navigation_module_compile_binding.json'
    compile_binding.write_text(json.dumps({'compile_commands_sha256':c.digest(build/'compile_commands.json'),
        'frozen_source_sha256':c.digest(c.ROOT/'teaql_core/tests/rollup_navigation_lifetime_8_2_0_tests.cpp'),
        'entry':bindings[0]},indent=2)+'\n')
    raw = subprocess.check_output(['ctest','--test-dir',str(build),'--show-only=json-v1'])
    registry = c.strict_json(raw.decode())
    name = 'module_migration_8_2_0_rollup_navigation_lifetime'
    selected = [row for row in registry['tests'] if row['name']==name]
    c.require(len(selected)==1 and selected[0]['command']==[str(binary)], 'The actual importing consumer must execute')
    inventory = c.BASE/'rollup_navigation_module_inventory.json.gz'
    inventory.write_bytes(gzip.compress(raw,mtime=0))
    junit = c.BASE/'rollup_navigation_module_results.xml'
    tests = c.BASE/'rollup_navigation_module_tests.log'
    test_command = ['ctest','--test-dir',str(build),'-R','^'+name+'$','--output-on-failure','--output-junit',str(junit)]
    with tests.open('w') as output:
        result = subprocess.run(test_command,cwd=c.ROOT,stdout=output,stderr=subprocess.STDOUT)
    executed = c.BASE/'rollup_navigation_module_LastTest.log'
    shutil.copyfile(build/'Testing/Temporary/LastTest.log',executed)
    rows = list(ET.parse(junit).iter('testcase'))
    c.require(result.returncode==0 and len(rows)==1 and rows[0].get('name')==name
              and all(rows[0].find(kind) is None for kind in ['failure','error','skipped']), 'The import consumer must pass without skips')
    validate_executed_commands(executed.read_text(),[[str(binary)]])
    c.require(production()==sources and c.digest(binary)==identity,'Functions/source or linked binary changed during qualification')
    report = {'schema':'teaql.cpp.rollup_navigation_module.v1','parent_sha256':c.digest(c.PARENT),
        'production_sha256':sources,'only_production_change':'teaql_core/src/lib.cppm',
        'functional_implementation_and_consumer_source_unchanged':True,
        'build_command':command,'build_exit_code':0,'test_command':test_command,'test_exit_code':result.returncode,
        'executed_tests':[name],'binary':str(binary.relative_to(c.ROOT)),'binary_sha256':identity,
        'runner_sha256':c.digest(Path(__file__)),
        'artifacts':{str(path.relative_to(c.ROOT)):c.digest(path) for path in [log,compile_binding,inventory,junit,tests,executed]},
        'whole_stage_complete':False,'whole_goal_complete':False}
    report_path.write_text(json.dumps(report,indent=2)+'\n')
    print('One actual import/ownership consumer passed; only two export declarations changed production')


if __name__=='__main__':
    main()
