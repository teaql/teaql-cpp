"""Check complete generated Checker evidence in direct and imported Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_checker_override_oracle as oracle
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run all generated Checker evidence checks')
    spec = importlib.util.spec_from_file_location('imported_generated_checker_oracle', Path(oracle.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(oracle.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/generated_checker_override_8_2_0_original.rs').read_bytes()
    rejected = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, RuntimeError, TypeError):
            rejected += 1
        else:
            raise ValueError('An altered generated Checker result was accepted')

    for module in [oracle, imported]:
        before = copy.deepcopy(original)
        module.observations(original, original, source)
        job.require(module.canonical(before) == module.canonical(original), 'Preserve original evidence')
        for kind in ['complete', 'artifact', 'source', 'reference', 'input', 'case', 'order',
                     'trace', 'managed', 'value', 'finding', 'path']:
            bad = copy.deepcopy(original)
            values = bad['maintainer_probe']['observation']
            row = values['cases'][0]
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'source': bad['maintainer_probe']['source_sha256'] = '0' * 64
            elif kind == 'reference': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'input': values['input'] += '\n'
            elif kind == 'case': values['cases'].pop()
            elif kind == 'order': values['cases'].reverse()
            elif kind == 'trace': row['trace'] = []
            elif kind == 'managed': row['managed'] = []
            elif kind == 'value': row['values']['score'] = 99
            elif kind == 'finding': next(v for v in values['cases'] if v['findings'])['findings'] = []
            elif kind == 'path': next(v for v in values['cases'] if v['findings'])['findings'][0]['instancePath'] += '/changed'
            reject(lambda: module.observations(bad, bad, source))
        reject(lambda: module.observations(original, original, bytearray(source)))
        previous = module.CORPUS
        with tempfile.TemporaryDirectory(prefix='teaql_checker_input_') as directory:
            path = Path(directory) / 'cases.json'
            path.write_bytes(previous.read_bytes() + b'\n')
            try:
                module.CORPUS = path
                reject(lambda: module.observations(original, original, source))
            finally:
                module.CORPUS = previous
        job.require(not Path(directory).exists(), 'Remove owned Checker input copies')
        module.observations(original, original, source)
    job.require(rejected == 28, 'Complete every direct/imported validation check')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        complete_records=48, corruptions_rejected=rejected, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
