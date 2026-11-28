"""Reject unrelated runtime, package and production-universe changes in both import forms."""
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile

import m6_request_state_sources as contract


def main():
    contract.require(not sys.argv[1:], 'The complete source transition has no filtering arguments')
    spec = importlib.util.spec_from_file_location('imported_request_state_sources', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    modules = [contract, imported]
    runtime = contract.expected_runtime()
    package = (contract.ROOT / 'CMakeLists.txt').read_bytes()
    pins = json.loads((contract.BASE / 'historical_query_current_binding_inputs.json').read_bytes())
    checksum = pins['acceptance_sha256']['CMakeLists.txt']
    rejected = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, OSError, TypeError):
            rejected += 1
        else:
            raise ValueError('An unqualified request source transition was admitted')

    for module in modules:
        module.validate_runtime(runtime)
        module.validate_package_cmake(package, checksum)
        for data in [b'', runtime + b'\n', runtime.decode(),
                     runtime.replace(b'        description_ = {};\n', b'', 1),
                     runtime.replace(b'        query.purpose_text.reset();\n', b'', 1),
                     runtime.replace(b'if (r != child.memory_resource())', b'if (false)', 1),
                     *[runtime.replace(after.encode(), before.encode(), 1)
                       for before, after in module.TRANSFORMS]]:
            reject(lambda data=data: module.validate_runtime(data))
        for data in [b'', package + b'\n', package.decode(),
                     package.replace(b'VERSION 0.2.0', b'VERSION 0.1.0', 1),
                     package.replace(b'COMPATIBLE_INTERFACE_STRING', b'INTERFACE_LINK_LIBRARIES', 1),
                     package.replace(b'cxx_std_20', b'cxx_std_17', 1)]:
            reject(lambda data=data: module.validate_package_cmake(data, checksum))

    sources = contract.current_sources()
    owned_bytes = 0
    with tempfile.TemporaryDirectory(prefix='teaql_m6_request_state_source_controls_') as temporary:
        owned = Path(temporary)
        for name in sources:
            destination = owned / name
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(contract.ROOT / name, destination)
            owned_bytes += destination.stat().st_size
        name = 'teaql_runtime/include/teaql/runtime/generated_query_matching.hpp'
        target = owned / name
        original = target.read_bytes()
        for module in modules:
            module.ROOT = owned
            module.current_sources()
            target.write_bytes(original + b'\n// unqualified owner change\n')
            reject(module.current_sources)
            target.unlink()
            reject(module.current_sources)
            target.symlink_to(contract.ROOT / name if module is imported else Path(__file__).resolve())
            reject(module.current_sources)
            target.unlink()
            target.write_bytes(original)
            extra = owned / 'teaql_core/include/teaql/core/unqualified_owner.hpp'
            extra.write_bytes(b'#pragma once\n')
            reject(module.current_sources)
            extra.unlink()
            module.current_sources()
            module.ROOT = Path(__file__).resolve().parents[2]
    contract.require(not owned.exists(), 'Remove every copied source after corruption controls')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        corruptions_rejected=rejected, complete_production_inputs=len(sources),
        owned_source_bytes_removed=owned_bytes, semantic_runtime_acceptance_claimed=False)))


if __name__ == '__main__':
    main()
