"""Check deferred execution owner admission and unchanged source registration."""
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile

import m6_parent_execution_sources as contract


def main():
    contract.require(not sys.argv[1:], 'No filtering of publication source admission is allowed')
    spec = importlib.util.spec_from_file_location('imported_publication_sources', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    root = contract.ROOT
    sources = contract.current_sources()
    cmake = (root / 'teaql_runtime/CMakeLists.txt').read_bytes()
    checksum = contract.parent.parent.predecessor()['cmake_sha256']
    rejected = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, OSError, TypeError):
            rejected += 1
        else:
            raise ValueError('An unrelated publication source/registration change was admitted')

    for module in [contract, imported]:
        module.validate_publication_cmake(cmake, checksum)
        for data in [b'', cmake + b'\n', cmake.decode(),
                     cmake.replace(b'    src/query_publication.cpp\n', b'', 1),
                     cmake.replace(b'    src/query_publication.cpp\n', b'    src/unqualified.cpp\n', 1)]:
            reject(lambda data=data: module.validate_publication_cmake(data, checksum))
    copied = 0
    with tempfile.TemporaryDirectory(prefix='teaql_publication_source_controls_') as temporary:
        owned = Path(temporary)
        for name in [*sources, 'teaql_runtime/CMakeLists.txt']:
            target = owned / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(root / name, target)
            copied += target.stat().st_size
        for module in [contract, imported]:
            module.ROOT = owned
            module.current_sources()
            for name in [*module.CHANGED, *module.OWNERS, 'teaql_runtime/include/teaql/runtime/entity_query.hpp',
                         'teaql_runtime/CMakeLists.txt']:
                target = owned / name
                original = target.read_bytes()
                target.write_bytes(original + b'\n// unqualified input\n')
                reject(module.current_sources)
                target.write_bytes(original)
            target = owned / 'teaql_runtime/src/query_publication.cpp'
            original = target.read_bytes()
            target.unlink()
            reject(module.current_sources)
            target.symlink_to(root / 'teaql_runtime/src/query_publication.cpp')
            reject(module.current_sources)
            target.unlink()
            target.write_bytes(original)
            extra = owned / 'teaql_runtime/include/teaql/runtime/unqualified.hpp'
            extra.write_bytes(b'#pragma once\n')
            reject(module.current_sources)
            extra.unlink()
            module.current_sources()
            module.ROOT = root
    contract.require(not owned.exists(), 'Remove every owned publication source control')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        corruptions_rejected=rejected, production_inputs=len(sources),
        owned_source_bytes_removed=copied, semantic_runtime_acceptance_claimed=False)))


if __name__ == '__main__':
    main()
