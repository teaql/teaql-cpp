"""Validate the declared source transition through direct and imported calls."""
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile

import module_factory_sources as gate


def main():
    gate.require(not sys.argv[1:], 'Run the complete Checker source-transition controls')
    spec = importlib.util.spec_from_file_location('imported_module_factory_sources', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    expected = gate.current_sources()
    _, _, candidate = gate.expected_sources()
    rejected = 0
    with tempfile.TemporaryDirectory(prefix='teaql_checker_source_controls_') as directory:
        owned = Path(directory)
        for name in set(expected) | set(candidate['additional_sha256']):
            target = owned / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(gate.ROOT / name, target)
        for module in [gate, imported]:
            previous_root = module.ROOT
            try:
                module.ROOT = owned
                module.require(module.current_sources() == expected, 'The isolated valid source copy must pass')
                attacks = ['teaql_runtime/include/teaql/runtime/checker.hpp', 'teaql_runtime/include/teaql/runtime/behavior.hpp', 'teaql_runtime/include/teaql/runtime/module.hpp', 'teaql_runtime/src/schema.cpp', 'teaql_core/src/value.cpp', 'teaql_runtime/src/checker_messages/catalog.cpp', 'teaql_runtime/src/checker_messages/rendering.cpp', 'teaql_runtime/src/checker_messages/undeclared.cpp', 'teaql_runtime/include/teaql/runtime/checker_messages.hpp', 'teaql_runtime/include/teaql/runtime/checker_message_renderer.hpp', 'teaql_runtime/include/teaql/runtime/detail/checker_rendering.hpp', 'teaql_runtime/src/check_result.cpp', 'teaql_runtime/include/teaql/runtime/detail/context/declarations.hpp', 'teaql_runtime/CMakeLists.txt', 'teaql_runtime/include/teaql/runtime.hpp', 'teaql_runtime/src/lib.cppm', 'modules/tests/teaql_runtime_lookup.cpp', 'docs/module_exports.json', '.clang-format-ignore', 'scripts/generate_checker_message_data.py', 'teaql_runtime/src/i18n.cpp']
                for index, name in enumerate(attacks):
                    target = owned / name
                    original = target.read_bytes() if target.is_file() else None
                    try:
                        if name == 'teaql_runtime/include/teaql/runtime/detail/checker_rendering.hpp':
                            target.unlink()
                        else:
                            target.write_bytes((original or b'') + b'\n')
                        try:
                            module.current_sources()
                        except (ValueError, RuntimeError, TypeError):
                            rejected += 1
                        else:
                            raise ValueError('An undeclared source transition was accepted: ' + name)
                    finally:
                        if original is None:
                            target.unlink()
                        else:
                            target.write_bytes(original)
                module.require(module.current_sources() == expected, 'Restored isolated inputs must pass')
                pins = json.loads((module.BASE / 'historical_query_current_binding_inputs.json').read_bytes())['acceptance_sha256']
                for name in ['teaql_runtime/CMakeLists.txt', 'docs/module_exports.json',
                             'modules/tests/teaql_runtime_lookup.cpp']:
                    data = (owned / name).read_bytes()
                    checksum = module.CMAKE_PREDECESSOR_SHA256 if name.endswith('CMakeLists.txt') else pins[name]
                    validate = (lambda body: module.validate_publication_cmake(body, checksum)) if name.endswith('CMakeLists.txt') else (
                        lambda body: module.validate_move_acceptance(name, body, checksum))
                    validate(data)
                    for bad in [data + b'\n', bytearray(data)]:
                        try:
                            validate(bad)
                        except (ValueError, RuntimeError, TypeError):
                            rejected += 1
                        else:
                            raise ValueError('A corrupted binding adapter input was accepted: ' + name)
            finally:
                module.ROOT = previous_root
    gate.require(not owned.exists() and gate.current_sources() == expected and rejected == 54,
                 'Keep complete valid/refused controls and remove owned source copies')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        production_inputs=len(expected), source_corruptions_rejected=rejected,
        owned_tree_removed=True, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
