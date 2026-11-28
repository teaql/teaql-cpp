"""Reject unqualified runtime E owners, registrations and acceptance transitions."""
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile

import m6_expression_runtime_sources as contract
from historical_query_current_bindings import PINS


def main():
    contract.require(not sys.argv[1:], 'Runtime E source admission has no filtering arguments')
    spec = importlib.util.spec_from_file_location('imported_expression_runtime_sources', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    root = contract.ROOT
    sources = contract.current_sources()
    _, outputs, _ = contract.transition()
    _, prior_outputs = contract.parent.transition()
    pins = json.loads(PINS.read_text())['acceptance_sha256']
    rejected = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, TypeError, OSError):
            rejected += 1
        else:
            raise ValueError('An undeclared runtime E source or export was admitted')

    for module in [contract, imported]:
        for name in module.ACCEPTANCE:
            data = (root / name).read_bytes()
            module.validate_move_acceptance(name, data, pins[name])
            for invalid in [b'', data + b'\n', data.decode()]:
                reject(lambda invalid=invalid: module.validate_move_acceptance(name, invalid, pins[name]))
            reject(lambda: module.validate_move_acceptance(name, data, '0' * 64))
        reject(lambda: module.validate_move_acceptance('unqualified', b'', '0' * 64))
    copied = 0
    with tempfile.TemporaryDirectory(prefix='teaql_expression_runtime_source_controls_') as temporary:
        owned = Path(temporary)
        names = {*sources, *outputs, *prior_outputs, 'teaql_runtime/CMakeLists.txt'}
        for name in names:
            target = owned / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(root / name, target)
            copied += target.stat().st_size
        for module in [contract, imported]:
            module.ROOT = owned
            module.current_sources()
            for name in dict.fromkeys([*outputs, *prior_outputs, *module.CHANGED, *module.OWNERS,
                                      'teaql_core/src/eval_location.cpp', 'teaql_runtime/CMakeLists.txt']):
                target = owned / name
                original = target.read_bytes()
                target.write_bytes(original + b'\n// undeclared change\n')
                reject(module.current_sources)
                target.write_bytes(original)
            target = owned / module.PUBLIC_HEADER
            original = target.read_bytes()
            target.unlink()
            reject(module.current_sources)
            target.symlink_to(root / module.PUBLIC_HEADER)
            reject(module.current_sources)
            target.unlink()
            target.write_bytes(original)
            extra = owned / 'teaql_runtime/include/teaql/runtime/unqualified.hpp'
            extra.write_bytes(b'#pragma once\n')
            reject(module.current_sources)
            extra.unlink()
            module.current_sources()
            module.ROOT = root
    contract.require(not owned.exists(), 'Remove the exact owned source control tree')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        corruptions_rejected=rejected, production_inputs=len(sources),
        owned_source_bytes_removed=copied, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
