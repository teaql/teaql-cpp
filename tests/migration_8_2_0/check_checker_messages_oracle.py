"""Validate public Checker originals in ordinary/optimized and imported use."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import checker_messages_oracle as oracle
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every public Checker evidence check')
    spec = importlib.util.spec_from_file_location('imported_checker_messages_oracle', Path(oracle.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(oracle.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/checker_messages_8_2_0_original.rs').read_bytes()
    rejected = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, RuntimeError, TypeError):
            rejected += 1
        else:
            raise ValueError('An altered public Checker observation was accepted')

    kinds = ['complete', 'artifact', 'source', 'reference', 'input', 'case', 'order',
             'message', 'warning', 'shape', 'revision', 'language', 'lookup_type',
             'ordinal', 'parse_result', 'merge_result']
    for module in [oracle, imported]:
        before = copy.deepcopy(original)
        module.observations(original, original, source)
        job.require(module.canonical(before) == module.canonical(original), 'Do not mutate the original')
        for kind in kinds:
            bad = copy.deepcopy(original)
            values = bad['maintainer_probe']['observation']
            row = values['cases'][0]['result']
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'source': bad['maintainer_probe']['source_sha256'] = '0' * 64
            elif kind == 'reference': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'input': values['input'] += '\n'
            elif kind == 'case': values['cases'].pop()
            elif kind == 'order': values['cases'].reverse()
            elif kind == 'message': row['message'] += ' tampered'
            elif kind == 'warning': row['warnings'].append('CHECKER_MESSAGE_RENDER_FALLBACK')
            elif kind == 'shape': row['shape'] = 'Deep'
            elif kind == 'revision': row['revision'] = 'changed-model'
            elif kind == 'language': row['language'] = 'ja'
            elif kind == 'lookup_type': row['exactLookup'] = 1
            elif kind == 'ordinal':
                next(item for item in values['cases'] if item['id'].startswith('ordinal/'))['result']['text'] = 'changed'
            elif kind == 'parse_result':
                next(item for item in values['cases'] if item['id'].startswith('catalog/reject_'))['result']['ok'] = True
            elif kind == 'merge_result':
                next(item for item in values['cases'] if item['id'] == 'merge/new_entity')['result']['revision'] = 'changed'
            reject(lambda: module.observations(bad, bad, source))
        reject(lambda: module.observations(original, original, bytearray(source)))
        previous = module.CORPUS
        with tempfile.TemporaryDirectory(prefix='teaql_checker_messages_input_') as directory:
            path = Path(directory) / 'cases.json'
            path.write_bytes(previous.read_bytes() + b'\n')
            try:
                module.CORPUS = path
                reject(lambda: module.observations(original, original, source))
            finally:
                module.CORPUS = previous
        job.require(not Path(directory).exists(), 'Remove owned public Checker input copies')
        module.observations(original, original, source)
    job.require(rejected == 36, 'Complete every direct/imported public Checker validation')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        complete_records=253, corruptions_rejected=rejected, candidate_runtime_qualified=False,
        whole_goal_complete=False)))


if __name__ == '__main__':
    main()
