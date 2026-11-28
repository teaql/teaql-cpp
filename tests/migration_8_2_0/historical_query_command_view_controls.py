"""Reject changes beyond the original command view's exact declared locations."""
import copy
import gzip
import importlib.util
import json
from pathlib import Path
import sys

from historical_query_inputs import BASE, require, strict_json
import historical_query_command_view as gate


def main():
    original = strict_json(gzip.decompress((BASE / 'historical_query_original_native/native/complete_inventory.json.gz').read_bytes()).decode())
    directory = BASE / 'historical_query_original_native_location_supplement'
    observed = strict_json(gzip.decompress((directory / 'original_location_command_view.json.gz').read_bytes()).decode())
    checkout = Path(next(row['command'][1] for row in original['tests']
                         if row['name'] == 'parity_custom_program_source_contracts')).parents[1]
    build = Path(next(row['command'][row['command'].index('--cpp') + 1] for row in observed['tests']
                      if row['name'] == 'composed_general_rust_parity')).parent
    spec = importlib.util.spec_from_file_location('imported_original_command_view', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    changes = []
    for kind in ['missing', 'duplicate', 'changed_binary', 'changed_comparator', 'extra_argument',
                 'source_path', 'working_directory', 'fixture', 'skipping', 'disabled', 'foreign_test',
                 'current_migration', 'unavailable_command']:
        value = copy.deepcopy(observed)
        rows = {row['name']: row for row in value['tests']}
        row = rows['composed_general_rust_parity']
        if kind == 'missing':
            value['tests'].remove(row)
        elif kind == 'duplicate':
            value['tests'].append(copy.deepcopy(row))
        elif kind == 'changed_binary':
            row['command'][row['command'].index('--cpp') + 1] = str(build / 'unrelated_probe')
        elif kind == 'changed_comparator':
            row['command'][1] = str(build / 'unrelated_comparator.py')
        elif kind == 'extra_argument':
            row['command'].append('--invented')
        elif kind == 'source_path':
            row['command'][1] = str(checkout / 'tests/parity/compare_composed_general_5_0_6.py')
        elif kind in ['working_directory', 'fixture']:
            key = 'WORKING_DIRECTORY' if kind == 'working_directory' else 'FIXTURES_REQUIRED'
            next(item for item in row['properties'] if item['name'] == key)['value'] = 'changed' if kind == 'working_directory' else []
        elif kind in ['skipping', 'disabled']:
            row['properties'].append({'name': 'SKIP_RETURN_CODE' if kind == 'skipping' else 'DISABLED',
                                      'value': 0 if kind == 'skipping' else True})
        elif kind == 'foreign_test':
            value['tests'].append({'name': 'invented', 'command': ['python3', '-c', 'pass'], 'properties': []})
        elif kind == 'current_migration':
            row['name'] = 'migration_8_2_0_unqualified_query'
        else:
            candidate = next(item for item in value['tests'] if 'command' not in item)
            candidate['command'] = ['invented']
        changes.append(value)
    rejected = 0
    for module in [gate, imported]:
        module.validate(original, observed, checkout, build)
        for value in changes:
            try:
                module.validate(original, value, checkout, build)
            except ValueError:
                rejected += 1
            else:
                raise ValueError('The original command view admitted a non-location change')
        for changed_checkout, changed_build in [(Path('relative'), build), (checkout, Path('relative'))]:
            try:
                module.validate(original, observed, changed_checkout, changed_build)
            except ValueError:
                rejected += 1
            else:
                raise ValueError('An implicit original location was accepted')
    require(rejected == 30, 'The complete direct/imported location controls are required')
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'direct_and_imported': True,
                      'corruptions_rejected': rejected, 'actual_view_verified': True,
                      'runtime_executed_by_controls': False}))


if __name__ == '__main__':
    main()
