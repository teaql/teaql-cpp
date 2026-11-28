"""Check complete Business-ID samples and actual native Info coordinates."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import business_id_sample_oracle as gate
from run_generator_compiler import ROOT, BASE, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every complete sample control')
    spec = importlib.util.spec_from_file_location('imported_business_sample_gate', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(gate.ORIGINAL.read_bytes())
    native = job.strict_json((BASE / 'm6_business_id_sample_native.json').read_bytes())
    source = (ROOT / 'tests/parity/business_id_sample_8_2_0_original.rs').read_bytes()
    job.require(native['complete'] is True and native['owned_directory_removed'] is True,
                'Use a completed actual native execution for source-coordinate controls')
    positives = rejected = 0

    def reject(function):
        nonlocal rejected
        try:
            function()
        except (ValueError, RuntimeError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise ValueError('Altered Business-ID sample evidence was accepted')

    original_kinds = ['complete', 'cleanup', 'source', 'artifact', 'reference', 'model',
        'input', 'family', 'case_count', 'case_order', 'round_count', 'report', 'before',
        'after', 'ids', 'allocations', 'logs', 'audit', 'fix', 'info', 'close']
    native_kinds = ['input', 'family', 'case_count', 'case_order', 'round_count', 'report',
        'before', 'after', 'ids', 'allocations', 'autocommit_type', 'logs', 'sql', 'params',
        'trace_chain', 'audit', 'governance', 'fix', 'messages', 'info_level', 'info_target',
        'info_message', 'info_count', 'source_count', 'source_file', 'source_function',
        'source_line', 'source_column', 'close', 'extra']
    for module in [gate, imported]:
        before = module.canonical(original)
        module.observations(original, original, source)
        expected = module.cpp_observations(original, original, source)
        module.comparison(native['actual'], expected)
        module.inputs()
        positives += 4
        for kind in original_kinds:
            bad = copy.deepcopy(original)
            values = bad['maintainer_probe']['observation']
            first = values['cases'][0]['value']
            call = first['rounds'][0]
            audited = next(r for c in values['cases'] for r in c['value']['rounds'] if r['audits'])
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'cleanup': bad['owned_directory_removed'] = False
            elif kind == 'source': bad['maintainer_probe']['source_sha256'] = '0' * 64
            elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'reference': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'model': bad['model_sha256'] = '0' * 64
            elif kind == 'input': values['input'] += '\n'
            elif kind == 'family': values['family'] = 'focused'
            elif kind == 'case_count': values['cases'].pop()
            elif kind == 'case_order': values['cases'].reverse()
            elif kind == 'round_count': first['rounds'].pop()
            elif kind == 'report': call['report']['error'] = 'changed'
            elif kind == 'before': call['before']['tenant'] = []
            elif kind == 'after': call['after']['tenant'] = []
            elif kind == 'ids': call['after']['ids'] = []
            elif kind == 'allocations': call['after']['allocations'].append({'changed': True})
            elif kind == 'logs': call['logs'].pop()
            elif kind == 'audit': audited['audits'].pop()
            elif kind == 'fix': call['fix_evidence'].append({'changed': True})
            elif kind == 'info': call['source_records'][0]['message'] += '!'
            elif kind == 'close': first['after_close']['autocommit'] = False
            job.require(module.canonical(bad) != before, 'An original corruption must alter data')
            reject(lambda: module.observations(bad, bad, source))
        for kind in native_kinds:
            bad = copy.deepcopy(native['actual'])
            first = bad['cases'][0]['value']
            call = first['rounds'][0]
            audited = next(r for c in bad['cases'] for r in c['value']['rounds'] if r['audits'])
            if kind == 'input': bad['input'] += '\n'
            elif kind == 'family': bad['family'] = 'focused'
            elif kind == 'case_count': bad['cases'].pop()
            elif kind == 'case_order': bad['cases'].reverse()
            elif kind == 'round_count': first['rounds'].pop()
            elif kind == 'report': call['report']['error'] = 'changed'
            elif kind == 'before': call['before']['tenant'] = []
            elif kind == 'after': call['after']['tenant'] = []
            elif kind == 'ids': call['after']['ids'] = []
            elif kind == 'allocations': call['after']['allocations'].append({'changed': True})
            elif kind == 'autocommit_type': call['after']['autocommit'] = 1
            elif kind == 'logs': call['logs'].pop()
            elif kind in ['sql', 'trace_chain']: call['logs'][0][kind] += '!'
            elif kind == 'params': call['logs'][0]['params'].append('changed')
            elif kind == 'audit': audited['audits'].pop()
            elif kind == 'governance': audited['audits'][0]['governance'] += '!'
            elif kind == 'fix': call['fix_evidence'].append({'changed': True})
            elif kind == 'messages': call['messages'][0] += '!'
            elif kind == 'info_level': call['source_records'][0]['level'] = 'WARN'
            elif kind == 'info_target': call['source_records'][0]['target'] += '!'
            elif kind == 'info_message': call['source_records'][0]['message'] += '!'
            elif kind == 'info_count': call['source_records'].pop()
            elif kind == 'source_count': call['native_sources'].pop()
            elif kind == 'source_file': call['native_sources'][0]['file'] = '/invented/source.hpp'
            elif kind == 'source_function': call['native_sources'][0]['function'] = 'invented::poll()'
            elif kind == 'source_line': call['native_sources'][0]['line'] = 0
            elif kind == 'source_column': call['native_sources'][0]['column'] += 1
            elif kind == 'close': first['after_close']['autocommit'] = False
            elif kind == 'extra': call['unexpected'] = True
            job.require(module.canonical(bad) != module.canonical(native['actual']),
                        'A native corruption must alter data')
            reject(lambda: module.comparison(bad, expected))
        reject(lambda: module.observations(original, original, source + b'\n'))
        reject(lambda: module.observations(original, original, bytearray(source)))
        mixed = copy.deepcopy(original)
        mixed['configuration'] = {}
        reject(lambda: module.observations(original, mixed, source))
        previous = module.CORPUS
        with tempfile.TemporaryDirectory(prefix='teaql_business_sample_controls_') as directory:
            path = Path(directory) / 'cases.json'
            path.write_bytes(previous.read_bytes() + b'\n')
            try:
                module.CORPUS = path
                reject(module.inputs)
            finally:
                module.CORPUS = previous
        job.require(not Path(directory).exists(), 'Remove owned temporary control inputs')
        job.require(module.canonical(original) == before, 'Never mutate original evidence')
    job.require(positives == 8 and rejected == 110, 'Complete every direct/imported control')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        positives=positives, corruptions_rejected=rejected, inputs=128, sample_calls=200,
        complete_info_records=770, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
