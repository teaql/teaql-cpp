"""Admit one explicit registry pointer read and reject unrelated source changes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys

import query_metadata_observer_sources as gate
from run_generator_compiler import load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every registry portability control')
    spec = importlib.util.spec_from_file_location('imported_registry_portability', gate.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    positives = rejected = 0
    for module in [gate, imported]:
        before = job.strict_json(module.REGISTRY_PREDECESSOR.read_bytes())
        after = job.strict_json(module.REGISTRY_CANDIDATE.read_bytes())
        previous = module.expected_sources()
        expected = module.registry_portability_transition(before, after, previous)
        facade_before = job.strict_json(module.FACADE_PREDECESSOR.read_bytes())
        job.require(expected == facade_before['production_sha256']
                    and module.qualified_sources() == module.current_sources()
                    and len(expected) == 497, 'Keep the exact registry stage and qualified current successors')
        positives += 1

        def reject(action):
            nonlocal rejected
            try:
                action()
            except (ValueError, RuntimeError, KeyError, TypeError):
                rejected += 1
            else:
                raise ValueError('An unqualified registry source change was accepted')

        for key, value in [('schema', 'changed'), ('production_sha256', {}),
                           ('all_owned_cpp_compilers_terminal', False), ('whole_goal_complete', True)]:
            invalid = copy.deepcopy(before)
            invalid[key] = value
            reject(lambda: module.registry_portability_transition(invalid, after, previous))
        owner = 'teaql_runtime/src/registry.cpp'
        invalid = copy.deepcopy(before)
        invalid['files'][owner]['source'] += '\n'
        reject(lambda: module.registry_portability_transition(invalid, after, previous))
        for key, value in [('schema', 'changed'), ('parent_candidate_sha256', '0' * 64),
                           ('predecessor_sha256', '0' * 64), ('production_modified', []),
                           ('production_modified', [owner, owner]), ('source', after['source'] + '\n'),
                           ('source_sha256', '0' * 64), ('runtime_semantics_changed', True),
                           ('execution_acceptance_claimed', True), ('whole_goal_complete', True)]:
            invalid = copy.deepcopy(after)
            invalid[key] = value
            reject(lambda: module.registry_portability_transition(before, invalid, previous))
        for name in [owner, next(name for name in previous if name != owner)]:
            invalid = copy.deepcopy(after)
            invalid['production_sha256'][name] = '0' * 64
            reject(lambda: module.registry_portability_transition(before, invalid, previous))
    job.require(positives == 2 and rejected == 34, 'Complete all direct/imported source controls')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), positives=positives,
                         corruptions_rejected=rejected, production_owners=497)))


if __name__ == '__main__':
    main()
