"""Exercise exact generated Checker source admission through direct/imported helpers."""
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile

import m6_generated_checker_sources as contract


def main():
    contract.require(not sys.argv[1:], 'Run the complete generated Checker source check')
    spec = importlib.util.spec_from_file_location('imported_generated_checker_sources', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    root = contract.ROOT
    sources = contract.current_sources()
    _, outputs, _ = contract.parent.parent.transition()
    _, earlier = contract.parent.parent.parent.transition()
    rejected = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, RuntimeError, OSError):
            rejected += 1
        else:
            raise ValueError('An undeclared Checker source change was accepted')

    with tempfile.TemporaryDirectory(prefix='teaql_generated_checker_sources_') as directory:
        owned = Path(directory)
        for name in {*sources, *outputs, *earlier, 'teaql_runtime/CMakeLists.txt'}:
            path = owned / name
            path.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(root / name, path)
        for module in [contract, imported]:
            module.ROOT = owned
            module.current_sources()
            for name in [module.HEADER, module.parent.HEADER,
                         'teaql_runtime/src/lib.cppm', 'teaql_runtime/CMakeLists.txt']:
                path = owned / name
                before = path.read_bytes()
                path.write_bytes(before + b'\n// undeclared Checker replacement\n')
                reject(module.current_sources)
                path.write_bytes(before)
            path = owned / module.HEADER
            before = path.read_bytes()
            path.unlink()
            reject(module.current_sources)
            path.symlink_to(root / module.HEADER)
            reject(module.current_sources)
            path.unlink()
            path.write_bytes(before)
            extra = owned / 'teaql_runtime/include/teaql/runtime/unqualified_checker.hpp'
            extra.write_bytes(b'#pragma once\n')
            reject(module.current_sources)
            extra.unlink()
            module.current_sources()
            module.ROOT = root
    contract.require(rejected == 14 and not owned.exists(), 'Complete all source checks and owned cleanup')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        corruptions_rejected=rejected, production_inputs=len(sources), whole_goal_complete=False)))


if __name__ == '__main__':
    main()
