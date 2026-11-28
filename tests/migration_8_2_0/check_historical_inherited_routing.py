"""Check the staged routing transition without reconfiguring a live build tree."""
import argparse
import ast
import copy
import importlib.util
import json
from pathlib import Path
import sys

import historical_inherited_business_routing as direct
from historical_query_inputs import ROOT, require, digest
from stream_capture_decision_contract import same


def controls():
    spec = importlib.util.spec_from_file_location('imported_inherited_routing', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    result = {'schema': 'teaql.cpp.historical_inherited_routing_preparation_controls.v1',
              'complete': False, 'optimized': bool(sys.flags.optimize), 'positives': 0,
              'refusals': 0, 'actual_configured_routing_verified': False,
              'active_routing_changed': False, 'whole_goal_complete': False}

    def reject(action):
        try:
            action()
        except (ValueError, KeyError, TypeError, OSError):
            result['refusals'] += 1
        else:
            raise RuntimeError('A source, historical route or current registration corruption was admitted')

    for module in [direct, imported]:
        for name, row in module.predecessor()['files'].items():
            body = module.expected_source(name)
            if name.endswith('.py'):
                tree = ast.parse(body)
                require(not any(isinstance(node, ast.Assert) for node in ast.walk(tree)),
                        'Acceptance remains unconditional under optimized Python')
            require(module.restore_source(name, body) == row['source'].encode(),
                    'Restore the exact source predecessor after validating the new body')
            result['positives'] += 1
            reject(lambda: module.restore_source(name, body + b'\n'))
            reject(lambda: module.restore_source(name, row['source'].encode()))
        for profile, directory, count in [('native', 'build_native_current', 9),
                                           ('modules_native', 'build_modules_native', 14)]:
            before = module.parent_inventory(profile)
            prepared = copy.deepcopy(before)
            names = set(module.names(profile))
            require(len(names) == count and module.admission.CURRENT_MODULE_GUARD not in names,
                    'Preserve explicit historical and current ownership')
            for row in prepared['tests']:
                if row['name'] in names:
                    row.update(module.expected_row(row))
            restored = module.restore_parent_inventory(prepared, ROOT / directory, profile)
            require(same(restored, before), 'Return every exact preceding test, including protected rows')
            result['positives'] += 1
            reject(lambda: module.restore_parent_inventory(before, ROOT / directory, profile))
            target = 'inherited_business_extensions_rust_parity'
            for kind in ['command', 'label', 'fixture', 'disabled', 'skip', 'duplicate',
                         'missing', 'current', 'unrelated', 'extra_caller']:
                bad = copy.deepcopy(prepared)
                rows = {row['name']: row for row in bad['tests']}
                row = rows[target]
                if kind == 'command':
                    row['command'].append('--unqualified')
                elif kind == 'duplicate':
                    bad['tests'].append(copy.deepcopy(row))
                elif kind == 'missing':
                    bad['tests'].remove(row)
                elif kind == 'extra_caller':
                    added = copy.deepcopy(row)
                    added['name'] = 'unqualified_inherited_receipt_caller'
                    bad['tests'].append(added)
                elif kind == 'current':
                    name = 'core_collection_contracts'
                    rows[name]['command'] = list(row['command'])
                elif kind == 'unrelated':
                    other = next(item for name, item in rows.items() if name not in names)
                    other['properties'].append({'name': 'UNQUALIFIED_PROPERTY', 'value': True})
                else:
                    key, value = {'label': ('LABELS', []), 'fixture': ('FIXTURES_REQUIRED', []),
                                  'disabled': ('DISABLED', True), 'skip': ('SKIP_RETURN_CODE', 0)}[kind]
                    row['properties'] = [p for p in row['properties'] if p['name'] != key]
                    row['properties'].append({'name': key, 'value': value})
                reject(lambda bad=bad: module.restore_parent_inventory(bad, ROOT / directory, profile))
    result.update(complete=True, source_sha256={str(Path(p).relative_to(ROOT)): digest(Path(p))
                                              for p in [direct.__file__, __file__]})
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--record', type=Path, required=True)
    args = parser.parse_args()
    require(not args.record.exists(), 'Preserve previous preparation controls')
    value = controls()
    args.record.write_text(json.dumps(value, indent=2) + '\n')
    print(json.dumps(value))


if __name__ == '__main__':
    main()
