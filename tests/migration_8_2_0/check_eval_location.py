"""Exercise whole-record E comparison and exact source admission in both Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile

import eval_location_oracle as oracle
import m6_expression_core_sources as sources


def imported(module, name):
    spec = importlib.util.spec_from_file_location(name, Path(module.__file__))
    result = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(result)
    return result


def main():
    sources.require(not sys.argv[1:], 'The complete Core E control has no selection arguments')
    rejected = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, TypeError, OSError, RuntimeError):
            rejected += 1
        else:
            raise ValueError('An incomplete observation or undeclared source was admitted')

    expected = oracle.expected()
    for module in [oracle, imported(oracle, 'imported_eval_location_oracle')]:
        sources.require(module.compare(expected) == 216, 'Require the full valid matrix')
        for value in [None, {}, '', 216, expected[:-1], expected[1:], list(reversed(expected)),
                      [expected[0], *expected], [*expected, expected[-1]]]:
            reject(lambda value=value: module.compare(value))
        for key in ['modelPath', 'failurePath', 'missingMember', 'original', 'broken', 'sibling', 'human', 'id']:
            bad = copy.deepcopy(expected)
            bad[0][key] = 'unqualified'
            reject(lambda bad=bad: module.compare(bad))
        for field in expected[0]['wire']:
            bad = copy.deepcopy(expected)
            del bad[0]['wire'][field]
            reject(lambda bad=bad: module.compare(bad))
        for value in [True, False, 0.0, '0', None]:
            bad = copy.deepcopy(expected)
            bad[0]['wire']['breakPointIndex'] = value
            reject(lambda bad=bad: module.compare(bad))
        for field in ['wire', 'overrideWire']:
            bad = copy.deepcopy(expected)
            bad[0][field]['entityId'] = 42
            reject(lambda bad=bad: module.compare(bad))
        bad = copy.deepcopy(expected)
        row = next(row for row in bad if row['wire']['expressionWithBrokenPoint'] is not None
                   and row['wire']['expressionWithBrokenPoint'] != row['wire']['originalExpression'])
        row['wire']['expressionWithBrokenPoint'] = row['wire']['originalExpression']
        reject(lambda: module.compare(bad))
    all_sources = sources.current_sources()
    _, outputs = sources.transition()
    root = sources.ROOT
    copied = 0
    with tempfile.TemporaryDirectory(prefix='teaql_eval_location_source_controls_') as temporary:
        owned = Path(temporary)
        for name in {*all_sources, *outputs, 'teaql_runtime/CMakeLists.txt'}:
            target = owned / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(root / name, target)
            copied += target.stat().st_size
        for module in [sources, imported(sources, 'imported_eval_location_sources')]:
            module.ROOT = owned
            module.current_sources()
            for name in [*outputs, *module.OWNERS, 'teaql_core/src/object_location.cpp',
                         'teaql_runtime/include/teaql/runtime/entity_expression.hpp',
                         'teaql_runtime/CMakeLists.txt']:
                target = owned / name
                original = target.read_bytes()
                target.write_bytes(original + b'\n// undeclared modification\n')
                reject(module.current_sources)
                target.write_bytes(original)
            name = next(iter(module.OWNERS))
            target = owned / name
            original = target.read_bytes()
            target.unlink()
            reject(module.current_sources)
            target.symlink_to(root / name)
            reject(module.current_sources)
            target.unlink()
            target.write_bytes(original)
            extra = owned / 'teaql_core/src/unqualified.cpp'
            extra.write_bytes(b'// undeclared owner\n')
            reject(module.current_sources)
            extra.unlink()
            module.current_sources()
            module.ROOT = root
    sources.require(not owned.exists(), 'Remove the exact owned source control tree')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        corruptions_rejected=rejected, complete_observations=216, production_inputs=len(all_sources),
        owned_source_bytes_removed=copied, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
