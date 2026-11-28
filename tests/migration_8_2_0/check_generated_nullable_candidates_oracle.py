"""Qualify complete current candidate evidence, input ancestry and native spellings."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_nullable_candidates_oracle as gate
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every candidate admission control')
    spec = importlib.util.spec_from_file_location('imported_nullable_candidates', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(gate.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/generated_nullable_candidates_8_2_0_original.rs').read_bytes()
    kinds = ['complete', 'artifact', 'source', 'model', 'reference', 'configuration',
             'input', 'case', 'order', 'loaded', 'copy', 'changed', 'e_wire', 'e_human',
             'query_filter', 'query_projection', 'sqlite_ids', 'sqlite_error',
             'saved', 'save_error', 'save_pending', 'before_storage', 'after_storage',
             'findings', 'native_expression', 'null_loaded', 'null_id', 'null_getter',
             'null_predicate', 'missing_id_path', 'availability_query', 'availability_sql',
             'null_noop_version', 'null_noop_storage']
    refused = 0

    def reject(call):
        nonlocal refused
        try:
            call()
        except (ValueError, RuntimeError, TypeError):
            refused += 1
        else:
            raise ValueError('Changed current candidate evidence was accepted')

    for module in [gate, imported]:
        before = module.canonical(original)
        raw = module.raw_observations(original, original, source)
        native = module.observations(original, original, source)
        _, cases = module.fixtures()
        for row, expected, case in zip(raw['cases'], native['cases'], cases):
            projected = copy.deepcopy(row)
            if case['input']['op'] == 'model':
                for view in projected['value'].values():
                    for value in [*view['expressions'], view['idExpression']]:
                        if value['state'] == 'NotLoaded':
                            for target, key in [(value, 'human'),
                                (value['wire'], 'originalExpression'),
                                (value['wire'], 'expressionWithBrokenPoint')]:
                                text = target[key]
                                if text is not None:
                                    for rust, cpp in module.NATIVE_CALLS.items():
                                        text = text.replace(rust, cpp)
                                    target[key] = text
            job.require(module.canonical(projected) == module.canonical(expected),
                        'Only declared E method spellings may change; keep all other fields exact')
        for kind in kinds:
            bad = copy.deepcopy(original)
            values = bad['maintainer_probe']['observation']
            model = values['cases'][0]['value']
            query = values['cases'][160]['value']
            sqlite = values['cases'][288]['value']
            saved = values['cases'][352]['value']
            null = values['cases'][388]['value']['before']
            missing = values['cases'][404]['value']['before']
            if kind == 'complete': bad['complete'] = 1
            elif kind == 'artifact': bad['maintainer_probe']['artifacts'] = {}
            elif kind == 'source': bad['maintainer_probe']['source_sha256'] = '0' * 64
            elif kind == 'model': bad['model_sha256'] = '0' * 64
            elif kind == 'reference': bad['references_after']['runtime_reference'] = '0' * 40
            elif kind == 'configuration': bad['configuration'] = {}
            elif kind == 'input': values['input'] += '\n'
            elif kind == 'case': values['cases'].pop()
            elif kind == 'order': values['cases'].reverse()
            elif kind == 'loaded': model['before']['loaded'] = True
            elif kind == 'copy': model['copy']['flags'][0] = True
            elif kind == 'changed': model['after']['changed'] = True
            elif kind == 'e_wire': model['before']['expressions'][0]['wire']['instancePath'] += '/changed'
            elif kind == 'e_human': model['before']['expressions'][0]['human'] += ' changed'
            elif kind == 'query_filter': query['filter'] += ' changed'
            elif kind == 'query_projection': query['projection'].pop()
            elif kind == 'sqlite_ids': sqlite['ids'].append(999)
            elif kind == 'sqlite_error': sqlite['error'] = 'changed'
            elif kind == 'saved': saved['saved']['version'] = 99
            elif kind == 'save_error': saved['error'] = 'changed'
            elif kind == 'save_pending': saved['pending'] = True
            elif kind == 'before_storage': saved['before']['document']['rows'][0]['quantity'] = 99
            elif kind == 'after_storage': saved['after']['tenant']['rows'][0]['name'] = 'changed'
            elif kind == 'findings': saved['diagnostics'].append({'changed': True})
            elif kind == 'native_expression':
                model['before']['expressions'][0]['wire']['originalExpression'] = 'already native'
            elif kind == 'null_loaded': null['loaded'] = False
            elif kind == 'null_id': null['id'] = 0
            elif kind == 'null_getter': null['idExpression'] = {'state':'Value','value':0}
            elif kind == 'null_predicate': null['expressions'][0] = {'state':'Null'}
            elif kind == 'missing_id_path': missing['idExpression']['wire']['instancePath'] = '/changed'
            elif kind == 'availability_query': values['cases'][420]['value']['filter'] += ' changed'
            elif kind == 'availability_sql': values['cases'][428]['value']['ids'].append(999)
            elif kind == 'null_noop_version': values['cases'][436]['value']['saved']['version'] = 99
            elif kind == 'null_noop_storage': values['cases'][436]['value']['after']['document']['rows'][0]['status'] = 11
            job.require(module.canonical(bad) != before, 'Every candidate corruption must change its input')
            reject(lambda: module.observations(bad, bad, source))
        reject(lambda: module.observations(original, original, bytearray(source)))
        reject(lambda: module.observations(original, original, source + b'\n'))
        reference = copy.deepcopy(original)
        reference['configuration'] = {}
        reject(lambda: module.observations(original, reference, source))
        previous, checksum = module.CORPUS, module.CORPUS_SHA256
        with tempfile.TemporaryDirectory(prefix='teaql_nullable_candidate_control_') as directory:
            path = Path(directory) / 'cases.json'
            try:
                path.write_bytes(previous.read_bytes() + b'\n')
                module.CORPUS = path
                reject(lambda: module.observations(original, original, source))
                for kind in ['base_hash', 'base_mapping']:
                    data = job.strict_json(previous.read_bytes())
                    if kind == 'base_hash': data['base_input_sha256'] = '0' * 64
                    else: data['cases'][0]['input']['candidate'] = 'invented'
                    path.write_text(json.dumps(data))
                    module.CORPUS_SHA256 = job.sha(path.read_bytes())
                    reject(module.fixtures)
            finally:
                module.CORPUS, module.CORPUS_SHA256 = previous, checksum
        job.require(not Path(directory).exists(), 'Remove owned candidate control inputs')
        module.observations(original, original, source)
        job.require(module.canonical(original) == before, 'Preserve every raw original candidate field')
    job.require(refused == 2 * (len(kinds) + 6), 'Complete every direct and imported candidate refusal')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        complete_cases=448, corruptions_rejected=refused, complete_input_ancestry=True,
        only_declared_native_method_spellings=True, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
