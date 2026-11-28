"""Check complete SQLite JSON evidence through direct and imported helpers."""
import copy
import importlib.util
import json
from pathlib import Path
import sys

import generated_model_json_sqlite_oracle as oracle
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run the complete SQLite JSON evidence check')
    spec = importlib.util.spec_from_file_location('imported_generated_model_json_sqlite_oracle', Path(oracle.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(oracle.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/generated_model_json_sqlite_8_2_0_original.rs').read_bytes()
    rejected = 0

    def reject(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, RuntimeError, TypeError):
            rejected += 1
        else:
            raise ValueError('Changed SQLite JSON evidence was accepted')

    for module in [oracle, imported]:
        before = copy.deepcopy(original)
        job.require(len(module.observations(original, original, source)) == 3,
                    'Observe every SQLite JSON query case')
        job.require(module.canonical(original) == module.canonical(before),
                    'Native method adaptation must preserve original evidence')
        job.require(module.canonical({'value': True}) != module.canonical({'value': 1}),
                    'A JSON boolean must not compare as an integer')
        for kind in ['complete', 'artifact', 'references', 'source_type', 'case', 'order',
                     'sql', 'read_work', 'boolean', 'json', 'text', 'wire']:
            bad = copy.deepcopy(original)
            values = bad['maintainer_probe']['observation']
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'references': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'case': values.pop()
            elif kind == 'order': values.reverse()
            elif kind == 'sql': values[0]['sql'] = []
            elif kind == 'read_work': values[0]['readStatements'] = 1
            elif kind == 'boolean': values[0]['json']['ok'] = 1
            elif kind == 'json': values[0]['json']['value'] = None
            elif kind == 'text': values[0]['json']['text'] += ' changed'
            elif kind == 'wire': values[0]['rank']['wire']['instancePath'] += '/changed'
            reject(lambda: module.observations(bad, bad,
                bytearray(source) if kind == 'source_type' else source))
    job.require(rejected == 24, 'Exercise every direct and imported SQLite JSON check')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        cases=3, physical_statements=5, corruptions_rejected=rejected, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
