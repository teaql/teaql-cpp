"""Direct/imported input corruption and fixture-edge controls for current source owners."""
import copy
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile

import historical_query_current_bindings as binding
import historical_query_active_routing as routing
from historical_query_inputs import ROOT, require, strict_json


def main():
    require(not sys.argv[1:], 'The complete binding control has no selection/skip arguments')
    spec = importlib.util.spec_from_file_location('imported_current_query_bindings', Path(binding.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    rejected = 0
    source_rejections = 0
    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, KeyError, TypeError, OSError):
            rejected += 1
        else:
            raise ValueError('An invalid current source/fixture binding was admitted')
    original = binding.pinned_inputs()
    with tempfile.TemporaryDirectory(prefix='teaql_current_query_bindings_controls_') as temporary:
        owned = Path(temporary)
        for name in original['acceptance_sha256']:
            target = owned / name
            require(target.resolve().is_relative_to(owned), 'Every copied source input must stay owned')
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT / name, target)
        for module in [binding, imported]:
            module.ROOT = owned
            module.pinned_inputs()
            selected = 'tests/CMakeLists.txt'
            target = owned / selected
            content = target.read_bytes()
            target.write_bytes(content + b'\n# unqualified input change\n')
            reject(module.pinned_inputs)
            target.unlink()
            reject(module.pinned_inputs)
            target.symlink_to(ROOT / selected)
            reject(module.pinned_inputs)
            target.unlink()
            target.write_bytes(content)
            module.pinned_inputs()
            module.ROOT = ROOT
            source_rejections += 3
    require(not owned.exists(), 'Remove every copied source/control byte after use')
    for profile in ['native', 'modules_native']:
        import subprocess
        build = ROOT / ('build_native_current' if profile == 'native' else 'build_modules_native')
        document = strict_json(subprocess.check_output(['ctest', '--test-dir', str(build), '--show-only=json-v1'], text=True))
        name = next(iter(routing.profile_spec(profile)['current_shared_source_owners']))
        for module in [binding, imported]:
            module.validate_fixture_edges(document, profile, name)
            for kind in ['missing_owner', 'missing_consumer', 'extra_consumer', 'extra_owner']:
                bad = copy.deepcopy(document)
                rows = {row['name']: row for row in bad['tests']}
                groups = module.properties(rows[name])['FIXTURES_SETUP']
                group = groups[0]
                consumer = next(key for key, row in rows.items()
                    if group in module.properties(row).get('FIXTURES_REQUIRED', []))
                def prop(row, key, value):
                    row['properties'] = [p for p in row['properties'] if p['name'] != key] + [
                        {'name': key, 'value': value}]
                if kind == 'missing_owner': prop(rows[name], 'FIXTURES_SETUP', [])
                elif kind == 'missing_consumer': prop(rows[consumer], 'FIXTURES_REQUIRED', [])
                elif kind == 'extra_consumer': prop(rows[routing.SETUP], 'FIXTURES_REQUIRED', [group])
                else: prop(rows[routing.SETUP], 'FIXTURES_SETUP', [group])
                reject(lambda: module.validate_fixture_edges(bad, profile, name))
        reject(lambda: binding.validate_fixture_edges(document, profile, 'unknown_source_owner'))
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'direct_and_imported': True,
        'corruptions_rejected': rejected, 'actual_source_corruptions_rejected': source_rejections,
        'current_source_inputs': len(original['acceptance_sha256']),
        'owned_control_tree_removed': True, 'runtime_execution_claimed': False}))


if __name__ == '__main__':
    main()
