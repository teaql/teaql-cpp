"""Exercise the unchanged complete M5 selection through direct/imported helpers."""
import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import sys

import m5_current_native_replay as gate


def main():
    gate.require(not sys.argv[1:], 'Run the complete current M5 selection controls')
    raw = subprocess.check_output(['ctest', '--test-dir', str(gate.ROOT / 'build_native_current'),
                                   '--show-only=json-v1'])
    document = gate.strict_json(raw.decode())
    spec = importlib.util.spec_from_file_location('imported_current_m5_selection', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    refusals = 0
    for module in [gate, imported]:
        names, targets = module.select(document)
        module.require(len(names) == 168 and len(targets) == 26,
                       'Keep every current diagnostic and optional-capability family')
        for kind in ['missing', 'extra', 'empty_command', 'missing_command', 'fixture',
                     'duplicate', 'empty_inventory', 'invalid_properties', 'invalid_command_type']:
            bad = copy.deepcopy(document)
            selected = next(row for row in bad['tests'] if row['name'] == names[0])
            if kind == 'missing': bad['tests'].remove(selected)
            elif kind == 'extra':
                extra = copy.deepcopy(selected)
                extra['name'] += '_unexpected'
                bad['tests'].append(extra)
            elif kind == 'empty_command': selected['command'] = []
            elif kind == 'missing_command': del selected['command']
            elif kind == 'fixture': selected.setdefault('properties', []).append(
                dict(name='FIXTURES_REQUIRED', value=['unreviewed_dependency']))
            elif kind == 'duplicate': bad['tests'].append(copy.deepcopy(selected))
            elif kind == 'empty_inventory': bad['tests'] = []
            elif kind == 'invalid_properties': selected['properties'] = False
            elif kind == 'invalid_command_type': selected['command'] = 'invalid'
            try:
                module.select(bad)
            except (ValueError, RuntimeError, TypeError):
                refusals += 1
            else:
                raise ValueError('An incomplete M5 selection was accepted: ' + kind)
        module.require(module.select(document) == (names, targets), 'Controls must not change valid input')
    gate.require(refusals == 18, 'Complete all direct/imported M5 selection refusals')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        selected_tests=168, selected_targets=26, corruptions_rejected=refusals,
        whole_goal_complete=False)))


if __name__ == '__main__':
    main()
