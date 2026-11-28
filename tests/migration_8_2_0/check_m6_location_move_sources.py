"""Exercise exact move admission, including imported optimized-Python helpers."""
import copy
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile

import location_move_recipe as recipe
import m6_location_move_sources as contract


def main():
    contract.require(not sys.argv[1:], 'No filtering of location move admission is allowed')
    spec = importlib.util.spec_from_file_location('imported_location_move_sources', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    root = contract.ROOT
    sources = contract.current_sources()
    value, outputs = contract.transition()
    rejected = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, OSError, TypeError):
            rejected += 1
        else:
            raise ValueError('An undeclared location move or registration was admitted')

    for module in [contract, imported]:
        for name in module.ACCEPTANCE:
            checksum = value['preimages'][name]['sha256']
            module.validate_move_acceptance(name, outputs[name], checksum)
            for data in [b'', outputs[name] + b'\n', outputs[name].decode()]:
                reject(lambda data=data: module.validate_move_acceptance(name, data, checksum))
            reject(lambda: module.validate_move_acceptance(name, outputs[name], '0' * 64))
        reject(lambda: module.validate_move_acceptance('unqualified', b'', '0' * 64))
        require_sources = recipe.expected_sources(value['preimages'])
        module.require(require_sources == outputs, 'The unchanged-body recipe is deterministic')
    for corrupt in [None, {}, dict(value['preimages'], extra={})]:
        reject(lambda corrupt=corrupt: recipe.expected_sources(corrupt))
    for name in recipe.PATHS:
        corrupt = copy.deepcopy(value['preimages'])
        corrupt[name]['sha256'] = '0' * 64
        reject(lambda corrupt=corrupt: recipe.expected_sources(corrupt))
    reject(lambda: recipe.between('second first', 'first', 'second'))
    reject(lambda: recipe.between('first second first', 'first', 'second'))
    reject(lambda: recipe.between('first', 'first', 'second'))
    copied = 0
    with tempfile.TemporaryDirectory(prefix='teaql_location_move_controls_') as temporary:
        owned = Path(temporary)
        for name in {*sources, *outputs, 'teaql_runtime/CMakeLists.txt'}:
            target = owned / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(root / name, target)
            copied += target.stat().st_size
        for module in [contract, imported]:
            module.ROOT = owned
            module.current_sources()
            for name in [*outputs, 'teaql_runtime/include/teaql/runtime/entity_query.hpp',
                         'teaql_runtime/CMakeLists.txt']:
                target = owned / name
                original = target.read_bytes()
                target.write_bytes(original + b'\n// undeclared change\n')
                reject(module.current_sources)
                target.write_bytes(original)
            target = owned / recipe.CORE_SOURCE
            original = target.read_bytes()
            target.unlink()
            reject(module.current_sources)
            target.symlink_to(root / recipe.CORE_SOURCE)
            reject(module.current_sources)
            target.unlink()
            target.write_bytes(original)
            extra = owned / 'teaql_core/include/teaql/core/unqualified.hpp'
            extra.write_bytes(b'#pragma once\n')
            reject(module.current_sources)
            extra.unlink()
            module.current_sources()
            module.ROOT = root
    contract.require(not owned.exists(), 'Remove the exact owned source-control tree')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        corruptions_rejected=rejected, production_inputs=len(sources),
        owned_source_bytes_removed=copied, semantic_runtime_acceptance_claimed=False)))


if __name__ == '__main__':
    main()
