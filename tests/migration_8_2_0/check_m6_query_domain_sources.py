"""Qualify exact copy-domain changes and the complete production inventory."""
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile

import m6_query_domain_sources as contract


def main():
    contract.require(not sys.argv[1:], 'No filtering of domain source controls is allowed')
    spec = importlib.util.spec_from_file_location('imported_query_domain_sources', Path(contract.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    runtime = contract.expected_runtime()
    variants = [b'', runtime + b'\n', runtime.decode(), contract.parent.expected_runtime()]
    for before, after in [
        (b'detail::reference_global(description_.id())', b'false'),
        (b'return user_context.make_global<detail::QueryDescription>(source);',
         b'return user_context.make_ref<detail::QueryDescription>(source);'),
        (b'description_(other.copy_description())',
         b'description_(binding_.get().make_ref<detail::QueryDescription>(other.description()))'),
        (b'auto copy = copy_description();',
         b'auto copy = binding_.get().make_ref<detail::QueryDescription>(description());'),
        (b'auto captured = selection();\n        auto result = std::move(captured).into_query();',
         b'auto result = coreQuery();'),
        (b'auto query = std::move(captured).into_query();\n        query.purpose_text.reset();',
         b'auto query = child.query.clone(r);\n        query.purpose_text.reset();')]:
        changed = runtime.replace(before, after, 1)
        contract.require(changed != runtime, 'Every corruption must change its intended input')
        variants.append(changed)
    rejected = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, OSError, TypeError):
            rejected += 1
        else:
            raise ValueError('An unqualified allocation-domain source was admitted')

    original_root = contract.ROOT
    for module in [contract, imported]:
        module.validate_runtime(runtime)
        for value in variants:
            reject(lambda value=value: module.validate_runtime(value))
    sources = contract.current_sources()
    copied_bytes = 0
    with tempfile.TemporaryDirectory(prefix='teaql_m6_domain_source_controls_') as temporary:
        owned = Path(temporary)
        for name in sources:
            target = owned / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(original_root / name, target)
            copied_bytes += target.stat().st_size
        name = contract.CHANGED
        target = owned / name
        original = target.read_bytes()
        for module in [contract, imported]:
            module.ROOT = owned
            module.current_sources()
            target.write_bytes(original + b'\n// unqualified change\n')
            reject(module.current_sources)
            target.unlink()
            reject(module.current_sources)
            target.symlink_to(original_root / name)
            reject(module.current_sources)
            target.unlink()
            target.write_bytes(original)
            extra = owned / 'teaql_runtime/include/teaql/runtime/unqualified.hpp'
            extra.write_bytes(b'#pragma once\n')
            reject(module.current_sources)
            extra.unlink()
            module.current_sources()
            module.ROOT = original_root
    contract.require(not owned.exists(), 'Remove all owned source controls')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        corruptions_rejected=rejected, production_inputs=len(sources),
        owned_source_bytes_removed=copied_bytes, runtime_acceptance_claimed=False)))


if __name__ == '__main__':
    main()
