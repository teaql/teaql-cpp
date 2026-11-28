"""Reproduce the original script's main/imported location checks without C++ builds."""
import argparse
import ast
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from historical_entity_runtime import install_auditor
from historical_inherited_business_replay import install_location
from historical_query_inputs import ROOT, require, strict_json, digest

ENTRY = 'scripts/inherited_business_driver_provenance_5_0_6.py'
CONTRACT = ROOT / 'tests/parity/inherited_business_driver_contracts_5_0_6.json'
EXECUTION = ROOT / 'docs/parity/inherited_business_driver_execution_5_0_6.json.gz'
IMPORT = '''import importlib.util,json,sys
name=sys.argv[2]
spec=importlib.util.spec_from_file_location(name,sys.argv[1])
module=importlib.util.module_from_spec(spec)
sys.modules[name]=module
spec.loader.exec_module(module)
module.validate(module.archive.read(module.Path(sys.argv[4])), module.archive.read(module.Path(sys.argv[3])))
print(json.dumps({'file': module.__file__}))
'''


def controls():
    result = {'schema': 'teaql.cpp.historical_inherited_location_controls.v1',
              'complete': False, 'optimized': bool(sys.flags.optimize),
              'positive_checks': 0, 'refusals': 0, 'steps': [],
              'current_runtime_acceptance': False, 'whole_goal_complete': False}
    with tempfile.TemporaryDirectory(prefix='teaql_inherited_location_controls_') as temporary:
        owned = Path(temporary)
        checkout = owned / 'checkpoint'
        before = checkout / ENTRY
        before.parent.mkdir(parents=True)
        shutil.copyfile(ROOT / ENTRY, before)
        control_name = 'tests/parity/verify_inherited_business_driver_controls_5_0_6.py'
        control_before = checkout / control_name
        control_before.parent.mkdir(parents=True)
        control_before.symlink_to(ROOT / control_name)
        rewrite = ROOT / 'tests/parity/verify_inherited_business_assert_rewrite_5_0_6.py'
        child_nodes = [node.value for node in ast.parse(rewrite.read_text()).body
                       if isinstance(node, ast.Assign) and len(node.targets) == 1
                       and isinstance(node.targets[0], ast.Name) and node.targets[0].id == 'CHILD']
        require(len(child_nodes) == 1, 'Keep the actual unchanged isolated-child launch protocol')
        isolated = ast.literal_eval(child_nodes[0])
        audit, overrides = install_auditor(owned, checkout)
        install_location(audit, checkout)
        environment = dict(os.environ, **overrides)
        environment['PYTHONPATH'] = os.pathsep.join([str(audit), str(ROOT / 'scripts')])
        environment.pop('PYTHONOPTIMIZE', None)
        base = [sys.executable, '-B'] + (['-O'] if sys.flags.optimize else [])
        commands = [
            (base + [str(before), 'verify', '--contracts', str(CONTRACT),
                     '--execution', str(EXECUTION)], True),
            (base + ['-c', IMPORT, str(before), 'inherited_business_driver_provenance_5_0_6',
                     str(CONTRACT), str(EXECUTION)], True),
            (base + ['-c', IMPORT, str(before), 'foreign_module',
                     str(CONTRACT), str(EXECUTION)], False),
            ([sys.executable, '-I', '-B'] + (['-O'] if sys.flags.optimize else [])
             + ['-c', isolated, str(control_before), '--contracts', str(CONTRACT),
                '--execution', str(EXECUTION)], True),
        ]
        for command, success in commands:
            child = subprocess.run(command, cwd=ROOT, env=environment, capture_output=True, text=True)
            result['steps'].append({'command': command, 'exit_code': child.returncode,
                                    'stdout': child.stdout, 'stderr': child.stderr})
            require((child.returncode == 0) is success, 'The original location probe differs')
            if success:
                result['positive_checks'] += 1
            else:
                require('Unexpected inherited validator module location' in child.stderr,
                        'Reject the unknown module before executing the old validator')
                result['refusals'] += 1
        records = [strict_json(path.read_text()) for path in audit.glob('inherited_location_*.json')]
        require(len(records) == 2 and {row['module'] for row in records}
                == {'__main__', 'inherited_business_driver_provenance_5_0_6'}
                and all(row['before'] == str(before) and row['after'] == str(ROOT / ENTRY)
                        and row['original_source_unchanged'] is True for row in records),
                'Retain actual main/imported path changes with the original bytes')
        original = before.read_bytes()
        before.write_bytes(original + b'\nchanged source\n')
        try:
            install_location(audit, checkout)
        except ValueError:
            result['refusals'] += 1
        else:
            raise RuntimeError('A changed original validator was admitted')
        before.write_bytes(original)
        result['owned_bytes_removed'] = sum(
            path.stat().st_size for path in owned.rglob('*') if path.is_file())
        result['source_sha256'] = {name: digest(ROOT / name) for name in [ENTRY,
            control_name, 'tests/parity/verify_inherited_business_assert_rewrite_5_0_6.py',
            'tests/migration_8_2_0/historical_inherited_business_replay.py',
            'tests/migration_8_2_0/check_historical_inherited_location.py']}
    result.update(complete=True, owned_directory_removed=not owned.exists())
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--record', type=Path, required=True)
    args = parser.parse_args()
    require(not args.record.exists(), 'Preserve the complete previous location controls')
    value = controls()
    args.record.write_text(json.dumps(value, indent=2) + '\n')
    print(json.dumps({key: value[key] for key in
                      ['complete', 'optimized', 'positive_checks', 'refusals', 'owned_directory_removed']}))


if __name__ == '__main__':
    main()
