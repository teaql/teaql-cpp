"""Check exact diagnostic gate replacements through direct and imported APIs."""
import importlib.util
import json
from pathlib import Path
import sys

import inherited_graph_diagnostic_sources as direct
from historical_query_inputs import ROOT, require


def main():
    require(not sys.argv[1:], 'Run every diagnostic source transition check')
    spec = importlib.util.spec_from_file_location('imported_graph_diagnostic_sources', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    positives = refused = 0

    def reject(action):
        nonlocal refused
        try:
            action()
        except (ValueError, RuntimeError, KeyError, TypeError):
            refused += 1
        else:
            raise RuntimeError('An unrelated diagnostic gate source change was admitted')

    for module in [direct, imported]:
        for name in sorted(module.OWNERS):
            previous = module.predecessor()['files'][name]
            body = (ROOT/name).read_bytes()
            module.validate_source(name, body, previous['sha256'])
            positives += 1
            reject(lambda: module.validate_source(name, body+b'\n', previous['sha256']))
            reject(lambda: module.validate_source(name, previous['source'].encode(), previous['sha256']))
            reject(lambda: module.validate_source(name, body, '0'*64))
        body = (ROOT/module.GUARD).read_bytes()
        module.validate_guard_source(body)
        positives += 1
        reject(lambda: module.validate_guard_source(body+b'\n'))
        reject(lambda: module.validate_guard_source(module.predecessor()['files'][module.GUARD]['source'].encode()))
        reject(lambda: module.validate_source('unrelated.py', b'', '0'*64))
    from historical_query_current_bindings import pinned_inputs
    current = pinned_inputs()
    require(len(current['production_sha256']) == 497 and len(current['acceptance_sha256']) == 716,
            'Preserve the complete current production/acceptance source guard')
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'positives': positives,
                      'corruptions_rejected': refused, 'production_inputs': 497, 'acceptance_inputs': 716}))


if __name__ == '__main__':
    main()
