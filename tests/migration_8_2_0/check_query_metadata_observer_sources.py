"""Exercise exact current runtime source transition in both Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import query_metadata_observer_sources as gate
from run_generator_compiler import load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every source-transition control')
    spec = importlib.util.spec_from_file_location('imported_query_metadata_observer_sources', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    positives = rejected = 0

    def reject(function):
        nonlocal rejected
        try:
            function()
        except (ValueError, RuntimeError, KeyError, TypeError):
            rejected += 1
        else:
            raise ValueError('An unqualified metadata-observer runtime source was accepted')

    for module in [gate, imported]:
        before = job.strict_json(module.PREDECESSOR.read_bytes())
        after = job.strict_json(module.CANDIDATE.read_bytes())
        previous, additional = before['production_sha256'], before['additional_sha256']
        expected = module.transition(before, after, previous, additional)
        job.require(module.current_sources() == module.qualified_sources() and len(expected) == 497,
                    'Admit the one exact correction and every unchanged production owner')
        positives += 2
        for key, value in [('schema', 'changed'), ('production_sha256', {}),
            ('additional_sha256', {}), ('all_previous_children_terminal', False),
            ('semantic_acceptance_of_future_changes', True), ('whole_goal_complete', True)]:
            bad = copy.deepcopy(before)
            bad[key] = value
            reject(lambda: module.transition(bad, after, previous, additional))
        owner = next(iter(module.MODIFIED))
        for kind in ['missing_image', 'changed_image', 'changed_checksum']:
            bad = copy.deepcopy(before)
            if kind == 'missing_image': del bad['files'][owner]
            elif kind == 'changed_image': bad['files'][owner]['source'] += '\n'
            else: bad['files'][owner]['sha256'] = '0' * 64
            reject(lambda: module.transition(bad, after, previous, additional))
        for key, value in [('schema', 'changed'), ('parent_candidate_sha256', '0' * 64),
            ('production_added', ['unreviewed.hpp']), ('production_modified', []),
            ('production_modified', [owner, owner]), ('semantic_acceptance', True),
            ('whole_goal_complete', True)]:
            bad = copy.deepcopy(after)
            bad[key] = value
            reject(lambda: module.transition(before, bad, previous, additional))
        for kind in ['unchanged', 'missing', 'invalid_hash', 'extra', 'unrelated']:
            bad = copy.deepcopy(after)
            if kind == 'unchanged': bad['production_sha256'][owner] = previous[owner]
            elif kind == 'missing': del bad['production_sha256'][owner]
            elif kind == 'invalid_hash': bad['production_sha256'][owner] = True
            elif kind == 'extra': bad['production_sha256']['unreviewed'] = '0' * 64
            else: bad['production_sha256'][next(name for name in previous if name != owner)] = '0' * 64
            reject(lambda: module.transition(before, bad, previous, additional))
        with tempfile.TemporaryDirectory(prefix='teaql_metadata_source_controls_') as directory:
            old_before, old_after = module.PREDECESSOR, module.CANDIDATE
            module.PREDECESSOR, module.CANDIDATE = Path(directory) / 'before.json', Path(directory) / 'after.json'
            try:
                module.PREDECESSOR.write_bytes(old_before.read_bytes())
                module.CANDIDATE.write_bytes(old_after.read_bytes())
                job.require(module.expected_sources() == expected, 'Admit exact copied source transitions')
                positives += 1
                module.PREDECESSOR.write_bytes(old_before.read_bytes() + b'\n')
                reject(module.expected_sources)
                module.PREDECESSOR.write_bytes(old_before.read_bytes())
                module.CANDIDATE.write_bytes(old_after.read_bytes() + b'\n')
                reject(module.expected_sources)
            finally:
                module.PREDECESSOR, module.CANDIDATE = old_before, old_after
        job.require(not Path(directory).exists(), 'Remove owned temporary source controls')
    job.require(positives == 6 and rejected == 46, 'Complete every direct/imported source control')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        positives=positives, corruptions_rejected=rejected, production_owners=497,
        qualified_owner_changes=1, semantic_acceptance=False, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
