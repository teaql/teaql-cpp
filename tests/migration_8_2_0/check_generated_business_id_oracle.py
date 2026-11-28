"""Exercise complete Business-ID evidence in ordinary and optimized Python."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_business_id_oracle as gate
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every Business-ID control')
    spec = importlib.util.spec_from_file_location('imported_business_id_gate', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(gate.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/generated_business_id_8_2_0_original.rs').read_bytes()
    kinds = ['complete','artifact','source','model','reference','input','case','case_order',
        'case_id','definition','namespace','digits','constructor_ok','constructor_storage',
        'number','pending','retry','allocation','day','missing_key','missing_root','immutable',
        'stored','audit','policy_order','checks','resolutions','fix_evidence']
    refused = 0

    def reject(call):
        nonlocal refused
        try:
            call()
        except (ValueError, RuntimeError, TypeError):
            refused += 1
        else:
            raise ValueError('Altered Business-ID evidence was accepted')

    for module in [gate, imported]:
        before = module.canonical(original)
        module.observations(original, original, source)
        for kind in kinds:
            bad = copy.deepcopy(original)
            values = bad['maintainer_probe']['observation']
            first = values['cases'][0]
            cases = {case['id']:case for case in values['cases']}
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'source': bad['maintainer_probe']['source_sha256'] = '0' * 64
            elif kind == 'model': bad['model_sha256'] = '0' * 64
            elif kind == 'reference': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'input': values['input'] += '\n'
            elif kind == 'case': values['cases'].pop()
            elif kind == 'case_order': values['cases'].reverse()
            elif kind == 'case_id': first['id'] += '/changed'
            elif kind == 'definition': values['definitions'][0]['profile'] = 'daily-sequence'
            elif kind == 'namespace': values['definitions'][1]['namespace'] = 'changed'
            elif kind == 'digits': values['definitions'][0]['preserveDigits'] = '6'
            elif kind == 'constructor_ok': values['constructors'][0]['ok'] = True
            elif kind == 'constructor_storage': values['constructors'][2]['storage'] = 'changed'
            elif kind == 'number': first['first']['number'] += 'X'
            elif kind == 'pending': first['before']['changes'][0]['originalVersion'] = 99
            elif kind == 'retry': cases['permuted/provider']['second']['number'] = 'changed'
            elif kind == 'allocation': first['stored']['allocations']['rows'][0]['current_level'] = 99
            elif kind == 'day': cases['permuted/day']['second']['number'] = cases['permuted/day']['first']['number']
            elif kind == 'missing_key': cases['permuted/key_missing']['first']['error']['human'] += ' changed'
            elif kind == 'missing_root': cases['permuted/root_missing']['first']['error']['human'] += ' changed'
            elif kind == 'immutable': cases['permuted/immutable']['second']['error']['findings'].pop()
            elif kind == 'stored': first['stored']['documents']['rows'][0]['document_number'] = 'changed'
            elif kind == 'audit': first['audits'].pop()
            elif kind == 'policy_order': first['plans'][0]['operations'].reverse()
            elif kind == 'checks': first['checks'].append('changed')
            elif kind == 'resolutions': first['resolutions'].pop()
            elif kind == 'fix_evidence': first['fixEvidence'].pop()
            job.require(module.canonical(bad) != module.canonical(original),
                        'A corruption must change the original input: ' + kind)
            reject(lambda: module.observations(bad, bad, source))
        reject(lambda: module.observations(original, original, bytearray(source)))
        reject(lambda: module.observations(original, original, source + b'\n'))
        reference = copy.deepcopy(original)
        reference['configuration'] = {}
        reject(lambda: module.observations(original, reference, source))
        previous = module.CORPUS
        with tempfile.TemporaryDirectory(prefix='teaql_business_id_controls_') as directory:
            path = Path(directory) / 'cases.json'
            path.write_bytes(previous.read_bytes() + b'\n')
            try:
                module.CORPUS = path
                reject(lambda: module.observations(original, original, source))
            finally:
                module.CORPUS = previous
        job.require(not Path(directory).exists(), 'Remove owned control inputs')
        module.observations(original, original, source)
        job.require(module.canonical(original) == before, 'Do not mutate original evidence')
    job.require(refused == 64, 'Complete every direct/imported Business-ID refusal')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize),direct_and_imported=True,
        complete_cases=16,corruptions_rejected=refused,whole_goal_complete=False)))


if __name__ == '__main__':
    main()
