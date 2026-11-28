"""Exercise the two staged version-aware joins in ordinary and optimized Python."""
import argparse
import ast
import copy
import importlib.util
import json
from pathlib import Path
import sys

import current_comparison_bindings as direct
from historical_query_inputs import ROOT, require, digest
from stream_capture_decision_contract import same


def controls():
    spec = importlib.util.spec_from_file_location('imported_current_comparison_bindings', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    result = {'complete': False, 'optimized': bool(sys.flags.optimize), 'positives': 0,
              'refusals': 0, 'actual_configured_routing_verified': False,
              'whole_goal_complete': False}

    def reject(action):
        try:
            action()
        except (ValueError, RuntimeError, KeyError, TypeError, IndexError):
            result['refusals'] += 1
        else:
            raise RuntimeError('A comparison/source binding corruption was admitted')

    for module in [direct, imported]:
        require(module.restore_routing_source('cmake/historical_query.cmake', module.expected_routing_source())
                == module.predecessor()['files']['cmake/historical_query.cmake']['source'].encode(),
                'Restore the exact preceding CMake body after checking both additions')
        tree = ast.parse(module.expected_helper_source())
        require(not any(isinstance(node, ast.Assert) for node in ast.walk(tree)),
                'The active routing helper must enforce checks under optimized Python')
        result['positives'] += 1
        reject(lambda: module.restore_routing_source('cmake/historical_query.cmake', module.expected_routing_source() + b'\n'))
        for profile, directory in [('native', 'build_native_current'), ('modules_native', 'build_modules_native')]:
            before = module.parent_inventory(profile)
            prepared = copy.deepcopy(before)
            for row in prepared['tests']:
                if row['name'] in module.JOINS:
                    row.update(module.expected_row(row, profile))
            build = ROOT / directory
            require(same(module.restore_join_inventory(prepared, build, profile), before),
                    'Keep the complete preceding registry and all fixture obligations')
            for kind in ['custom', 'paired']:
                checked = module.validate_join(prepared, build, profile, kind)
                require(checked['custom_comparisons'] == 160 and checked['source_cohorts'] == 35
                        and checked['selected_source_members'] == 180 and checked['narrow_observations'] == 376,
                        'Keep the complete original binding responsibilities')
                result['positives'] += 1
            extended = copy.deepcopy(prepared)
            extra = {'name': 'migration_8_2_0_independent_current_positive',
                     'command': [sys.executable, '-c', 'pass'],
                     'properties': [{'name': 'LABELS', 'value': ['migration_8_2_0', 'core']}]}
            extended['tests'].append(extra)
            require(same(module.restore_join_inventory(extended, build, profile), before),
                    'Preserve the older independent-current positive extension contract')
            result['positives'] += 1
            for key, value in [('LABELS', ['historical_5_0_6', 'migration_8_2_0']),
                               ('FIXTURES_REQUIRED', ['historical_query_5_0_6']),
                               ('DISABLED', True), ('SKIP_RETURN_CODE', 0)]:
                bad = copy.deepcopy(extended)
                row = bad['tests'][-1]
                row['properties'] = [p for p in row['properties'] if p['name'] != key]
                row['properties'].append({'name': key, 'value': value})
                reject(lambda bad=bad: module.restore_join_inventory(bad, build, profile))
            reject(lambda: module.restore_join_inventory(before, build, profile))
            for kind in ['command', 'fixture', 'duplicate', 'missing', 'current', 'extra']:
                bad = copy.deepcopy(prepared)
                rows = {row['name']: row for row in bad['tests']}
                selected = rows[next(iter(module.JOINS))]
                if kind == 'command':
                    selected['command'].append('--unknown')
                elif kind == 'fixture':
                    selected['properties'] = [row for row in selected['properties'] if row['name'] != 'FIXTURES_REQUIRED']
                elif kind == 'duplicate':
                    bad['tests'].append(copy.deepcopy(selected))
                elif kind == 'missing':
                    bad['tests'].remove(selected)
                elif kind == 'current':
                    rows['core_collection_contracts']['command'] = list(selected['command'])
                else:
                    extra = copy.deepcopy(selected)
                    extra['name'] = 'unqualified_binding_caller'
                    bad['tests'].append(extra)
                reject(lambda bad=bad: module.restore_join_inventory(bad, build, profile))
        tests = {row['name']: row for row in prepared['tests']}
        for kind in ['baseline', 'member', 'projection', 'duplicate_pair']:
            manifest, paired = module.artifact(module.MANIFEST), module.artifact(module.PAIRED)
            if kind == 'baseline':
                manifest['runtime_commit'] = '0' * 40
            elif kind == 'member':
                manifest['rows'][0]['members'][0]['pointer'] = ['missing_member']
            elif kind == 'projection':
                manifest['rows'][0]['members'][0]['value_sha256'] = '0' * 64
            else:
                paired['rows'][-1] = copy.deepcopy(paired['rows'][0])
            reject(lambda: module.cohort_bindings(manifest, paired, tests))
        reject(lambda: module.parent_inventory('unknown'))
    result.update(complete=True, source_sha256={str(Path(path).relative_to(ROOT)): digest(Path(path))
                                              for path in [direct.__file__, __file__]})
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--record', type=Path, required=True)
    args = parser.parse_args()
    require(not args.record.exists(), 'Preserve previous comparison binding controls')
    value = controls()
    with args.record.open('x') as output:
        output.write(json.dumps(value, indent=2) + '\n')
    print(json.dumps(value))


if __name__ == '__main__':
    main()
