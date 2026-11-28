"""Exercise complete operand declaration validation through direct/imported helpers."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import sample_operands_oracle as direct
from run_generator_compiler import BASE, load_worker


def main():
    job = load_worker()
    spec = importlib.util.spec_from_file_location('sample_operands_imported_controls', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    rejected = 0
    accepted = 0

    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError, ValueError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise RuntimeError('Corrupt operand declaration evidence was accepted')

    for module in [direct, imported]:
        raw, models = module.fixtures()
        job.require(len(models) == 8, 'Admit every actual operand declaration in the positive control')
        accepted += 1
        for change in ['expected', 'missing', 'order', 'duplicate', 'kind', 'input_type',
            'input_value', 'old_hash', 'old_index', 'old_model', 'old_name', 'model_hash',
            'model_path', 'namespace', 'unknown_key']:
            bad = job.strict_json(raw)
            if change == 'expected':
                bad['historical_expected_results_used'] = True
            elif change == 'missing':
                bad['models'].pop()
            elif change == 'order':
                bad['models'][0], bad['models'][1] = bad['models'][1], bad['models'][0]
            elif change == 'duplicate':
                bad['models'][1] = copy.deepcopy(bad['models'][0])
            elif change == 'kind':
                bad['models'][0]['kind'] = 'unqualified'
            elif change == 'input_type':
                bad['models'][0]['input'] = 17
            elif change == 'input_value':
                bad['models'][0]['input'] = '18'
            elif change == 'old_hash':
                bad['models'][0]['historical_input_sha256'] = '0' * 64
            elif change == 'old_index':
                bad['models'][0]['historical_case_index'] = 1
            elif change == 'old_model':
                bad['models'][0]['historical_model'] = '<root/>'
            elif change == 'old_name':
                bad['models'][0]['historical_model_name'] = 'unqualified'
            elif change == 'model_hash':
                bad['models'][0]['model_sha256'] = '0' * 64
            elif change == 'model_path':
                bad['models'][0]['model'] = '/tmp/unbound.xml'
            elif change == 'namespace':
                bad['models'][0]['namespace'] = 'unqualified'
            else:
                bad['models'][0]['expected'] = {'parsed': True}
            reject(lambda: module.corpus_values(bad))
        previous = module.CORPUS, module.CORPUS_SHA256
        with tempfile.TemporaryDirectory(prefix='teaql_sample_operands_controls_') as directory:
            path = Path(directory) / 'inputs.json'
            path.write_bytes(raw + b'\n')
            try:
                module.CORPUS = path
                reject(module.fixtures)
            finally:
                module.CORPUS, module.CORPUS_SHA256 = previous
        for kind in module.KINDS:
            record = job.strict_json((BASE / f'm6_sample_operands_{kind}_original_worker.json').read_bytes())
            observed = module.source_record(record, kind)
            job.require(observed['runtime_acceptance'] is False,
                        'Source admission must not imply runtime acceptance')
            accepted += 1
            for key, value in [('complete', False), ('model_sha256', '0' * 64),
                ('references_after', {}), ('original_sources_after', {}), ('worker_sha256', '0' * 64),
                ('owned_directory_removed', False), ('publication_directory_removed', False),
                ('outcome', 'resolved' if kind.startswith('cross_') else 'compiler_refusal')]:
                bad = dict(record)
                bad[key] = value
                reject(lambda: module.source_record(bad, kind))
            if kind.startswith('cross_'):
                for change in ['errors', 'compiler_exit']:
                    bad = dict(record)
                    if change == 'errors':
                        bad['compiler_errors'] = []
                    else:
                        bad['steps'] = copy.deepcopy(record['steps'])
                        next(step for step in bad['steps'] if step['label'] == 'original_compile')['exit_code'] = 0
                    reject(lambda: module.source_record(bad, kind))
            else:
                for label in ['observer_compile', 'configuration_observer_compile', 'scalar_observer_compile',
                              'native_metadata_observer_compile']:
                    bad = dict(record, steps=copy.deepcopy(record['steps']))
                    command = next(step for step in bad['steps'] if step['label'] == label)['command']
                    command[command.index('--extern') + 1] = 'unrelated=/tmp/unbound.rlib'
                    reject(lambda: module.compiler_artifacts(bad))
                for change in ['scalar', 'limit', 'child', 'native_metadata']:
                    bad = dict(record)
                    if change in ['scalar', 'child']:
                        bad['scalar_types'] = copy.deepcopy(record['scalar_types'])
                        if change == 'child':
                            bad['scalar_types'].pop()
                        else:
                            bad['scalar_types'][1]['properties'][1]['rust_type'] = 'unqualified'
                    elif change == 'limit':
                        bad['configuration'] = copy.deepcopy(record['configuration'])
                        bad['configuration'][1]['limit'] = '18'
                    else:
                        bad['native_metadata'] = dict(record['native_metadata'], models=[['Item', 'Platform']])
                    reject(lambda: module.source_record(bad, kind))
        reject(lambda: module.source_record({}, 'unqualified'))
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        complete_declarations=8, positive_controls=accepted, corruptions_rejected=rejected,
        source_admitted_models=6, actual_source_compiler_refusals=2,
        runtime_acceptance=False, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
