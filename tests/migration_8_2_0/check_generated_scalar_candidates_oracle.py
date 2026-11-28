"""Qualify complete scalar/temporal evidence, ancestry and genuine source refusals."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_scalar_candidates_oracle as gate
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every scalar candidate admission control')
    spec = importlib.util.spec_from_file_location('imported_scalar_candidates', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(gate.ORIGINAL.read_bytes())
    refusal = job.strict_json(gate.REFUSAL.read_bytes())
    source = (ROOT / 'tests/parity/generated_scalar_candidates_8_2_0_original.rs').read_bytes()
    kinds = ['complete', 'artifact', 'source', 'model', 'reference', 'configuration',
             'input', 'case', 'order', 'tree', 'rows', 'id', 'version', 'json',
             'error', 'sql', 'parameter', 'comment', 'purpose', 'log_count', 'scalar_type',
             'target_loaded', 'target_value']
    refused = 0

    def reject(call):
        nonlocal refused
        try:
            call()
        except (ValueError, RuntimeError, TypeError):
            refused += 1
        else:
            raise ValueError('Altered scalar candidate evidence was accepted')

    for module in [gate, imported]:
        before = module.canonical(original)
        module.observations(original, original, source)
        module.reference_refusal(refusal)
        for kind in kinds:
            bad = copy.deepcopy(original)
            values = bad['maintainer_probe']['observation']
            first = values['cases'][0]['value']
            populated = next(row['value'] for row in values['cases'] if row['value']['rows'])
            logged = next(row['value'] for row in values['cases'] if row['value']['logs'])
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'source': bad['maintainer_probe']['source_sha256'] = '0' * 64
            elif kind == 'model': bad['model_sha256'] = '0' * 64
            elif kind == 'reference': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'configuration': bad['configuration'] = {}
            elif kind == 'input': values['input'] += '\n'
            elif kind == 'case': values['cases'].pop()
            elif kind == 'order': values['cases'].reverse()
            elif kind == 'tree': first['filter'] += ' changed'
            elif kind == 'rows': populated['rows'].pop()
            elif kind == 'id': populated['rows'][0]['id'] = 999
            elif kind == 'version': populated['rows'][0]['version'] = True
            elif kind == 'json': populated['rows'][0]['json'] = {'changed': True}
            elif kind == 'error': first['error'] = 'changed'
            elif kind == 'sql': logged['logs'][0]['sql'] += ' changed'
            elif kind == 'parameter': logged['logs'][0]['params'].append('changed')
            elif kind == 'comment': logged['logs'][0]['comment'] = 'changed'
            elif kind == 'purpose': logged['logs'][0]['purpose'] = 'changed'
            elif kind == 'log_count': logged['logs'].pop()
            elif kind == 'scalar_type': bad['scalar_types'] = []
            elif kind == 'target_loaded': populated['rows'][0]['targetLoaded'] = 'changed'
            elif kind == 'target_value': populated['rows'][0]['targetValue'] = {'changed':True}
            job.require(module.canonical(bad) != before, 'Each scalar corruption must change its input')
            reject(lambda: module.observations(bad, bad, source))
        reject(lambda: module.observations(original, original, bytearray(source)))
        reject(lambda: module.observations(original, original, source + b'\n'))
        reference = copy.deepcopy(original)
        reference['configuration'] = {}
        reject(lambda: module.observations(original, reference, source))
        previous, checksum = module.CORPUS, module.CORPUS_SHA256
        with tempfile.TemporaryDirectory(prefix='teaql_scalar_candidate_control_') as directory:
            path = Path(directory) / 'cases.json'
            try:
                module.CORPUS = path
                path.write_bytes(previous.read_bytes() + b'\n')
                reject(lambda: module.observations(original, original, source))
                for kind in ['model_hash', 'input_hash', 'sql_hash', 'target_value',
                             'companion_value', 'case_mapping', 'type_declaration']:
                    data = job.strict_json(previous.read_bytes())
                    group = data['groups'][0]
                    if kind == 'model_hash': group['source_model_sha256'] = '0' * 64
                    elif kind == 'input_hash': group['historical_input_sha256'] = '0' * 64
                    elif kind == 'sql_hash': group['historical_sql_sha256'] = '0' * 64
                    elif kind == 'target_value': group['sql'] += "UPDATE document_data SET choice_text='changed' WHERE id=10;"
                    elif kind == 'companion_value': group['sql'] += 'UPDATE document_data SET choice_integer=99 WHERE id=10;'
                    elif kind == 'case_mapping': data['cases'][0]['input']['minimal'] = True
                    elif kind == 'type_declaration': group['field'] = 'choice_integer'
                    path.write_text(json.dumps(data))
                    module.CORPUS_SHA256 = job.sha(path.read_bytes())
                    reject(module.fixtures)
            finally:
                module.CORPUS, module.CORPUS_SHA256 = previous, checksum
        job.require(not Path(directory).exists(), 'Remove owned scalar control inputs')
        for kind in ['complete', 'outcome', 'errors', 'code', 'message', 'exit', 'cpp', 'model']:
            bad = copy.deepcopy(refusal)
            if kind == 'complete': bad['complete'] = False
            elif kind == 'outcome': bad['outcome'] = 'resolved'
            elif kind == 'errors': bad['compiler_errors'].pop()
            elif kind == 'code': bad['compiler_errors'][0]['code'] = 'E0000'
            elif kind == 'message': bad['compiler_errors'][0]['message'] += ' changed'
            elif kind == 'exit': next(s for s in bad['steps'] if s['label'] == 'original_compile')['exit_code'] = 0
            elif kind == 'cpp': bad['cpp_sources'] = {}
            elif kind == 'model': bad['model_sha256'] = '0' * 64
            reject(lambda: module.reference_refusal(bad))
        module.observations(original, original, source)
        job.require(module.canonical(original) == before, 'Preserve complete raw scalar observations')
    job.require(refused == 2 * (len(kinds) + 4 + 7 + 8),
                'Complete every direct/imported scalar and source-refusal control')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        complete_cases=376, corruptions_rejected=refused, complete_input_ancestry=True,
        actual_bool_compiler_refusal=True, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
