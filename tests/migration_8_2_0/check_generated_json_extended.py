"""Validate complete configured and batch observations in both Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_json_extended_oracle as oracle
from run_generator_compiler import ROOT, BASE, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every configured JSON and batch evidence check')
    spec = importlib.util.spec_from_file_location('imported_generated_json_extended', Path(oracle.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    rejected = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, RuntimeError, TypeError):
            rejected += 1
        else:
            raise ValueError('Changed configured JSON or batch evidence was accepted')

    for module in [oracle, imported]:
        cases = [(BASE / filename, False) for filename, _ in module.CONFIGURATIONS.values()]
        cases.append((module.BATCH_ORIGINAL, True))
        for path, batch in cases:
            original = job.strict_json(path.read_bytes())
            source = (ROOT / ('tests/parity/generated_json_batch_8_2_0_original.rs' if batch
                else 'tests/parity/generated_model_json_8_2_0_original.rs')).read_bytes()
            validate = module.batch_observations if batch else module.configuration_observations
            before = copy.deepcopy(original)
            validate(original, original, source)
            job.require(module.canonical(before) == module.canonical(original), 'Keep original evidence immutable')
            job.require(module.canonical({'ok': True}) != module.canonical({'ok': 1}), 'Keep JSON scalar types exact')
            for kind in ['complete', 'artifact', 'source', 'references', 'input', 'profile',
                         'case', 'order', 'mapping', 'boolean', 'value', 'text', 'wire', 'human']:
                bad = copy.deepcopy(original)
                values = bad['maintainer_probe']['observation']
                result = values['cases'][0]['result']
                if kind == 'complete': bad['complete'] = 1
                elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
                elif kind == 'source': bad['maintainer_probe']['source_sha256'] = '0' * 64
                elif kind == 'references': bad['references_after']['runtime_reference'] = '0' * 40
                elif kind == 'input': values['input'] += '\n'
                elif kind == 'profile': values['defaultProfile'] = 'Unknown'
                elif kind == 'case': values['cases'].pop()
                elif kind == 'order': values['cases'].reverse()
                elif kind == 'mapping': values['mappings']['Academy'].pop('rank')
                elif kind == 'boolean': result['ok'] = 1
                elif kind == 'value': result['values' if batch else 'value'] = None
                elif kind == 'text': result['texts' if batch else 'text'] = None
                elif kind == 'wire':
                    next(row for row in values['cases'] if not row['result']['ok'])['result']['wire']['code'] = 'CHANGED'
                elif kind == 'human':
                    next(row for row in values['cases'] if not row['result']['ok'])['result']['human'] += ' changed'
                reject(lambda: validate(bad, bad, source))
            reject(lambda: validate(original, original, bytearray(source)))
            name = 'BATCH_CORPUS' if batch else 'CORPUS'
            previous = getattr(module, name)
            with tempfile.TemporaryDirectory(prefix='teaql_json_extended_input_') as directory:
                changed = Path(directory) / 'cases.json'
                changed.write_bytes(previous.read_bytes() + b'\n')
                try:
                    setattr(module, name, changed)
                    reject(lambda: validate(original, original, source))
                finally:
                    setattr(module, name, previous)
            job.require(not Path(directory).exists(), 'Remove the owned JSON input copy')
            validate(original, original, source)
    job.require(rejected == 96, 'Exercise every direct and imported evidence check')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        configured_records=286, batch_records=102, corruptions_rejected=rejected, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
