"""Reject altered rendering evidence in ordinary, optimized and imported use."""
import copy
import argparse
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    parser = argparse.ArgumentParser(description=__doc__)
    args = parser.parse_args()
    import checker_module_oracle as oracle
    spec = importlib.util.spec_from_file_location('imported_checker_rendering_oracle', Path(oracle.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(oracle.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/checker_module_8_2_0_original.rs').read_bytes()
    rejected = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, RuntimeError, TypeError):
            rejected += 1
        else:
            raise ValueError('Altered Context rendering evidence was accepted')

    kinds = ['complete', 'artifact', 'source', 'reference', 'input', 'profile', 'profile_duplicate',
             'case', 'case_order', 'human', 'debug', 'wire', 'warning', 'cached_source',
             'action', 'calls', 'error', 'equal']
    for module in [oracle, imported]:
        before = copy.deepcopy(original)
        module.observations(original, original, source)
        job.require(module.canonical(before) == module.canonical(original), 'Do not mutate original evidence')
        for kind in kinds:
            bad = copy.deepcopy(original)
            values = bad['maintainer_probe']['observation']
            profile = values['profiles'][0]
            row = profile['cases'][0]
            finding = row['observation']['snapshots'][0]['findings'][0]
            snapshot = row['observation']['snapshots'][0]
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'source': bad['maintainer_probe']['source_sha256'] = '0' * 64
            elif kind == 'reference': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'input': values['input'] += '\n'
            elif kind == 'profile': profile['id'] = 'altered'
            elif kind == 'profile_duplicate': values['profiles'].append(copy.deepcopy(profile))
            elif kind == 'case': profile['cases'].pop()
            elif kind == 'case_order': profile['cases'].reverse()
            elif kind == 'human': finding['human'] += ' altered'
            elif kind == 'debug': finding['debug'] += ' altered'
            elif kind == 'wire': finding['wire'] = []
            elif kind == 'warning': row['warnings'].append('CHECKER_MESSAGE_RENDER_FALLBACK')
            elif kind == 'cached_source': row['observation']['cachedSource'] = []
            elif kind == 'action': snapshot['action'] = 'altered'
            elif kind == 'calls': snapshot['calls'].append({'altered': True})
            elif kind == 'error': snapshot['error'] = 'altered'
            elif kind == 'equal': snapshot['equal'] = 1
            reject(lambda: module.observations(bad, bad, source))
        reject(lambda: module.observations(original, original, bytearray(source)))
        previous = module.CORPUS
        with tempfile.TemporaryDirectory(prefix='teaql_checker_rendering_input_') as directory:
            path = Path(directory) / 'cases.json'
            path.write_bytes(previous.read_bytes() + b'\n')
            try:
                module.CORPUS = path
                reject(lambda: module.observations(original, original, source))
            finally:
                module.CORPUS = previous
        job.require(not Path(directory).exists(), 'Remove owned rendering input copies')
        module.observations(original, original, source)
    job.require(rejected == 40, 'Complete every direct/imported rendering evidence check')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        family='module', complete_records=120,
        corruptions_rejected=rejected, candidate_runtime_qualified=False,
        whole_goal_complete=False)))


if __name__ == '__main__':
    main()
