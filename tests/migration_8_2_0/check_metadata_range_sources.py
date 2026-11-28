"""Admit only the two constrained dereference overloads, including imported use."""
import copy
import importlib.util
import json
import sys

import query_metadata_observer_sources as direct
from run_generator_compiler import load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every range source control')
    spec = importlib.util.spec_from_file_location('imported_metadata_range_sources', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    positives = refused = 0
    for module in [direct, imported]:
        before = job.strict_json(module.RANGE_PREDECESSOR.read_bytes())
        after = job.strict_json(module.RANGE_CANDIDATE.read_bytes())
        previous = before['production_sha256']
        expected = module.range_compatibility_transition(before, after, previous)
        collection_before = job.strict_json(module.COLLECTION_PREDECESSOR.read_bytes())
        collection_after = job.strict_json(module.COLLECTION_CANDIDATE.read_bytes())
        job.require(expected == collection_before['production_sha256']
                    and module.qualified_sources() == module.current_sources()
                    and len(expected) == 497, 'Check the full exact current runtime source set')
        positives += 1

        def reject(action):
            nonlocal refused
            try:
                action()
            except (ValueError, RuntimeError, KeyError, TypeError):
                refused += 1
            else:
                raise RuntimeError('An unrelated metadata range source change was admitted')

        owner = 'teaql_core/include/teaql/core/detail/metadata_fields.hpp'
        for key, value in [('schema', 'wrong'), ('parent_candidate_sha256', '0' * 64),
                           ('production_sha256', {}), ('all_owned_cpp_compilers_terminal', False),
                           ('whole_goal_complete', True)]:
            bad = copy.deepcopy(before)
            bad[key] = value
            reject(lambda: module.range_compatibility_transition(bad, after, previous))
        bad = copy.deepcopy(before)
        bad['files'][owner]['source'] += '\n'
        reject(lambda: module.range_compatibility_transition(bad, after, previous))
        for key, value in [('schema', 'wrong'), ('parent_candidate_sha256', '0' * 64),
                           ('predecessor_sha256', '0' * 64), ('production_modified', []),
                           ('production_modified', [owner, owner]), ('source', after['source'] + '\n'),
                           ('source_sha256', '0' * 64), ('diff', after['diff'] + '\n'),
                           ('compatibility_restoration', False), ('ownership_domains_changed', True),
                           ('execution_acceptance_claimed', True), ('whole_goal_complete', True)]:
            bad = copy.deepcopy(after)
            bad[key] = value
            reject(lambda: module.range_compatibility_transition(before, bad, previous))
        for name in [owner, next(n for n in previous if n != owner)]:
            bad = copy.deepcopy(after)
            bad['production_sha256'][name] = '0' * 64
            reject(lambda: module.range_compatibility_transition(before, bad, previous))
        current = module.collection_compatibility_transition(collection_before, collection_after, expected)
        from build_declaration_sources import qualify
        job.require(qualify(current) == module.current_sources(), 'Bind the exact declaration successor')
        positives += 1
        for key, value in [('all_owned_cpp_compilers_terminal', False), ('production_sha256', {}),
                           ('parent_candidate_sha256', '0' * 64), ('files', {})]:
            bad = copy.deepcopy(collection_before)
            bad[key] = value
            reject(lambda: module.collection_compatibility_transition(bad, collection_after, expected))
        for key, value in [('production_sha256', {}), ('parent_candidate_sha256', '0' * 64),
                           ('predecessor_sha256', '0' * 64),
                           ('source', collection_after['source'] + '\n'),
                           ('compatibility_restoration', False), ('whole_goal_complete', True)]:
            bad = copy.deepcopy(collection_after)
            bad[key] = value
            reject(lambda: module.collection_compatibility_transition(collection_before, bad, expected))
    job.require(positives == 4 and refused == 60, 'Complete every direct/imported source decision')
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'positives': positives,
                      'corruptions_rejected': refused, 'production_owners': 497}))


if __name__ == '__main__':
    main()
