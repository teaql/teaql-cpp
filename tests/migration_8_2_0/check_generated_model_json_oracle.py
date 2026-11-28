"""Exercise valid and invalid generated JSON evidence in both Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_model_json_oracle as oracle
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run the complete generated JSON evidence check')
    spec = importlib.util.spec_from_file_location('imported_generated_model_json_oracle', Path(oracle.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(oracle.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/generated_model_json_8_2_0_original.rs').read_bytes()
    rejected = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, RuntimeError, TypeError):
            rejected += 1
        else:
            raise ValueError('Changed generated JSON evidence was accepted')

    for module in [oracle, imported]:
        expected = copy.deepcopy(original)
        module.observations(original, original, source)
        job.require(module.canonical(original) == module.canonical(expected),
                    'Validation must preserve original evidence')
        for kind in ['complete', 'artifact', 'source', 'references', 'input', 'case', 'mapping',
                     'boolean', 'value', 'wire', 'human']:
            bad = copy.deepcopy(original)
            values = bad['maintainer_probe']['observation']
            if kind == 'complete': bad['complete'] = False
            elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'source': bad['maintainer_probe']['source_sha256'] = '0' * 64
            elif kind == 'references': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'input': values['input'] += '\n'
            elif kind == 'case': values['cases'].pop()
            elif kind == 'mapping': values['mappings']['Academy'].pop('rank')
            elif kind == 'boolean': values['cases'][0]['result']['ok'] = 1
            elif kind == 'value': values['cases'][0]['result']['value'] = None
            elif kind == 'wire':
                next(row for row in values['cases'] if not row['result']['ok'])['result']['wire']['code'] = 'CHANGED'
            elif kind == 'human':
                next(row for row in values['cases'] if not row['result']['ok'])['result']['human'] += ' changed'
            reject(lambda: module.observations(bad, bad, source))
        reject(lambda: module.observations(original, original, bytearray(source)))
        with tempfile.TemporaryDirectory(prefix='teaql_generated_json_input_control_') as directory:
            path = Path(directory) / 'cases.json'
            path.write_bytes(module.CORPUS.read_bytes() + b'\n')
            before = module.CORPUS
            try:
                module.CORPUS = path
                reject(lambda: module.observations(original, original, source))
            finally:
                module.CORPUS = before
        job.require(not Path(directory).exists(), 'Remove the owned JSON input control')
        module.observations(original, original, source)
    job.require(rejected == 26, 'Exercise every direct and imported validation control')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        cases=143, corruptions_rejected=rejected, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
