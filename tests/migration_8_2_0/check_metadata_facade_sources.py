"""Qualify exact facade source transitions without accepting unrelated changes."""
import copy
import importlib.util
import json
import sys

import query_metadata_observer_sources as gate
from run_generator_compiler import load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run all facade source controls')
    spec = importlib.util.spec_from_file_location('imported_facade_sources', gate.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    positives = rejected = 0

    def reject(action):
        nonlocal rejected
        try:
            action()
        except (ValueError, RuntimeError, KeyError, TypeError):
            rejected += 1
        else:
            raise ValueError('An unqualified facade source transition was accepted')

    for module in [gate, imported]:
        before = job.strict_json(module.FACADE_PREDECESSOR.read_bytes())
        after = job.strict_json(module.FACADE_CANDIDATE.read_bytes())
        previous = before['production_sha256']
        expected = module.facade_compatibility_transition(before, after, previous)
        range_before = job.strict_json(module.RANGE_PREDECESSOR.read_bytes())
        job.require(range_before['production_sha256'] == expected
                    and module.current_sources() == module.qualified_sources() and len(expected) == 497,
                    'Keep the exact facade stage and qualified current successors')
        positives += 1
        for key, value in [('schema', 'changed'), ('production_sha256', {}),
                           ('all_owned_cpp_compilers_terminal', False), ('whole_goal_complete', True)]:
            invalid = copy.deepcopy(before)
            invalid[key] = value
            reject(lambda: module.facade_compatibility_transition(invalid, after, previous))
        for key, value in [('schema', 'changed'), ('parent_candidate_sha256', '0' * 64),
                           ('predecessor_sha256', '0' * 64), ('production_modified', []),
                           ('compatibility_restoration', False), ('ownership_domains_changed', True),
                           ('execution_acceptance_claimed', True), ('whole_goal_complete', True)]:
            invalid = copy.deepcopy(after)
            invalid[key] = value
            reject(lambda: module.facade_compatibility_transition(before, invalid, previous))
        for owner in after['production_modified']:
            for key in ['source', 'sha256', 'diff']:
                invalid = copy.deepcopy(after)
                invalid['files'][owner][key] += 'corrupt'
                reject(lambda: module.facade_compatibility_transition(before, invalid, previous))
        invalid = copy.deepcopy(after)
        invalid['production_sha256'][next(name for name in previous if name not in after['files'])] = '0' * 64
        reject(lambda: module.facade_compatibility_transition(before, invalid, previous))
    job.require(positives == 2 and rejected == 44, 'Complete all direct/imported facade controls')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), positives=positives,
                         corruptions_rejected=rejected, production_owners=497)))


if __name__ == '__main__':
    main()
