"""Check the exact default-path insertion through direct and imported helpers."""
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile

import m6_generated_expression_sources as contract


def main():
    contract.require(not sys.argv[1:], 'No filtering of constructor source admission is allowed')
    spec = importlib.util.spec_from_file_location('imported_generated_expression_sources', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    root = contract.ROOT
    sources = contract.current_sources()
    _, outputs, _ = contract.parent.transition()
    _, earlier = contract.parent.parent.transition()
    rejected = 0
    copied = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, TypeError, OSError):
            rejected += 1
        else:
            raise ValueError('An undeclared default-path source change was admitted')

    with tempfile.TemporaryDirectory(prefix='teaql_expression_constructor_controls_') as temporary:
        owned = Path(temporary)
        for name in {*sources, *outputs, *earlier, 'teaql_runtime/CMakeLists.txt'}:
            target = owned / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(root / name, target)
            copied += target.stat().st_size
        for module in [contract, imported]:
            module.ROOT = owned
            module.current_sources()
            for name in [module.HEADER, *outputs, 'teaql_runtime/CMakeLists.txt']:
                path = owned / name
                original = path.read_bytes()
                path.write_bytes(original + b'\n// undeclared constructor change\n')
                reject(module.current_sources)
                path.write_bytes(original)
            path = owned / module.HEADER
            original = path.read_bytes()
            path.unlink()
            reject(module.current_sources)
            path.symlink_to(root / module.HEADER)
            reject(module.current_sources)
            path.unlink()
            path.write_bytes(original)
            extra = owned / 'teaql_runtime/include/teaql/runtime/unqualified_constructor.hpp'
            extra.write_bytes(b'#pragma once\n')
            reject(module.current_sources)
            extra.unlink()
            module.current_sources()
            module.ROOT = root
    contract.require(not owned.exists(), 'Remove the exact owned constructor source controls')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        corruptions_rejected=rejected, production_inputs=len(sources),
        owned_source_bytes_removed=copied, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
