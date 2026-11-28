"""Qualify the complete source transition through direct and imported helpers."""
import copy
import importlib.util
import json
from pathlib import Path
import tempfile

import sample_info_sources as direct
from run_generator_compiler import load_worker


def main():
    job = load_worker()
    spec = importlib.util.spec_from_file_location('sample_info_imported_controls', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    accepted, rejected = 0, 0

    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError, ValueError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise RuntimeError('An unqualified sample Info source transition was accepted')

    for module in [direct, imported]:
        before = job.strict_json(module.PREDECESSOR.read_bytes())
        after = job.strict_json(module.CANDIDATE.read_bytes())
        previous, additional = before['production_sha256'], before['additional_sha256']
        expected, extras = module.transition(before, after, previous, additional)
        job.require(len(expected) == 497 and extras == after['additional_sha256']
            and module.current_sources() == expected, 'Admit all actual runtime/catalog owners')
        accepted += 2
        for key, value in [('schema', 'unqualified'), ('all_previous_children_terminal', False),
                           ('semantic_acceptance_of_future_changes', True), ('whole_goal_complete', True),
                           ('production_sha256', {}), ('additional_sha256', {})]:
            bad = dict(before)
            bad[key] = value
            reject(lambda: module.transition(bad, after, previous, additional))
        for key, value in [('schema', 'unqualified'), ('parent_candidate_sha256', '0' * 64),
                           ('semantic_acceptance', True), ('whole_goal_complete', True),
                           ('production_modified', []), ('production_modified', sorted(module.MODIFIED) * 2),
                           ('production_added', ['unreviewed.hpp']), ('additional_modified', []),
                           ('additional_modified', sorted(module.ADDITIONAL) * 2)]:
            bad = dict(after)
            bad[key] = value
            reject(lambda: module.transition(before, bad, previous, additional))
        for name in sorted(module.MODIFIED | module.ADDITIONAL):
            for action in ['missing_image', 'forged_image', 'unchanged_candidate', 'missing_candidate', 'invalid_hash']:
                pre, candidate = copy.deepcopy(before), copy.deepcopy(after)
                bucket = 'production_sha256' if name in module.MODIFIED else 'additional_sha256'
                if action == 'missing_image': del pre['files'][name]
                elif action == 'forged_image': pre['files'][name]['source'] += '\n'
                elif action == 'unchanged_candidate': candidate[bucket][name] = pre[bucket][name]
                elif action == 'missing_candidate': del candidate[bucket][name]
                else: candidate[bucket][name] = True
                reject(lambda: module.transition(pre, candidate, previous, additional))
        for bucket, baseline in [('production_sha256', previous), ('additional_sha256', additional)]:
            name = next(name for name in baseline if name not in module.MODIFIED | module.ADDITIONAL)
            bad = copy.deepcopy(after)
            bad[bucket][name] = '0' * 64
            reject(lambda: module.transition(before, bad, previous, additional))
            bad = copy.deepcopy(after)
            bad[bucket]['unreviewed'] = '0' * 64
            reject(lambda: module.transition(before, bad, previous, additional))
        old_before, old_after = module.PREDECESSOR, module.CANDIDATE
        with tempfile.TemporaryDirectory(prefix='teaql_sample_info_source_controls_') as directory:
            module.PREDECESSOR, module.CANDIDATE = Path(directory) / 'before.json', Path(directory) / 'after.json'
            try:
                module.PREDECESSOR.write_bytes(old_before.read_bytes())
                module.CANDIDATE.write_bytes(old_after.read_bytes())
                job.require(module.expected_sources()[0] == expected, 'Admit exact copied transition files')
                accepted += 1
                module.PREDECESSOR.write_bytes(old_before.read_bytes() + b'\n')
                reject(module.expected_sources)
                module.PREDECESSOR.write_bytes(old_before.read_bytes())
                module.CANDIDATE.write_bytes(old_after.read_bytes() + b'\n')
                reject(module.expected_sources)
            finally:
                module.PREDECESSOR, module.CANDIDATE = old_before, old_after
    print(json.dumps(dict(optimized=bool(__import__('sys').flags.optimize), direct_and_imported=True,
        production_owners=497, qualified_owner_changes=4, qualified_catalog_changes=2,
        positive_controls=accepted, corruptions_rejected=rejected, semantic_acceptance=False,
        whole_goal_complete=False)))


if __name__ == '__main__':
    main()
