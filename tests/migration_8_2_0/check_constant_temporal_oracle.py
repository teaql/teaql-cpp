"""Exercise complete current temporal/clock/source gates under ordinary and -O Python."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import constant_temporal_oracle as direct
from run_generator_compiler import ROOT, BASE, load_worker


def main():
    job = load_worker()
    spec = importlib.util.spec_from_file_location('temporal_imported_controls', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    source = (ROOT / 'tests/parity/constant_temporal_8_2_0_original.rs').read_bytes()
    rejected = 0

    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError, ValueError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise RuntimeError('Corrupt current temporal evidence was accepted')

    for module in [direct, imported]:
        oracle = job.strict_json((BASE / 'm6_constant_temporal_required_original_worker.json').read_bytes())
        module.observations(oracle, oracle, source)
        refusal = job.strict_json((BASE / 'm6_constant_temporal_optional_original_worker.json').read_bytes())
        module.source_boundary(refusal)
        clock = module.clock_binding('required')
        for key, value in [('complete', False), ('outcome', 'compiler_refusal'),
            ('model_sha256', '0' * 64), ('references_after', {}),
            ('original_sources_after', {}), ('owned_directory_removed', False),
            ('publication_directory_removed', False), ('maintenance_sqlite_observer', False)]:
            bad = dict(oracle)
            bad[key] = value
            reject(lambda: module.observations(bad, oracle, source))
        reject(lambda: module.observations(oracle, oracle, source + b'\n'))
        for change in ['outcome', 'errors', 'references', 'publication', 'observer']:
            bad = dict(refusal)
            if change == 'outcome':
                bad['outcome'] = 'resolved'
            elif change == 'errors':
                bad['compiler_errors'] = []
            elif change == 'references':
                bad['references_after'] = {}
            elif change == 'publication':
                bad['publication_directory_removed'] = False
            else:
                bad['maintainer_probe'] = {}
            reject(lambda: module.source_boundary(bad))
        for change in ['incomplete', 'source', 'compiler', 'binary', 'cleanup', 'flags', 'terminal']:
            bad = copy.deepcopy(clock)
            if change == 'incomplete':
                bad['complete'] = False
            elif change == 'source':
                bad['clock_source_sha256'] = '0' * 64
            elif change == 'compiler':
                bad['compiler_sha256'] = '0' * 64
            elif change == 'binary':
                bad['clock_binary_sha256'] = '0' * 64
            elif change == 'cleanup':
                bad['owned_directory_removed'] = False
            elif change == 'flags':
                command = bad['steps'][1]['command']
                command[command.index('-O2')] = '-O0'
            else:
                bad['steps'][-1]['exit_code'] = 1
            reject(lambda: module.validate_clock_record(bad))
        raw, cases = module.fixtures('required')
        values = oracle['maintainer_probe']['observation']
        populated_index = next(index for index, case in enumerate(values['cases'])
                               if case['value']['rounds'][0]['after']['priority_data'])
        for change in ['missing_case', 'wrong_id', 'wrong_order', 'wrong_kind', 'wrong_input',
            'missing_round', 'missing_after_close', 'missing_ids', 'missing_column',
            'wall_type', 'system_wall', 'monotonic', 'business_clock', 'round_tick', 'missing_evidence']:
            bad = dict(values)
            bad['cases'] = list(values['cases'])
            bad['cases'][0] = copy.deepcopy(bad['cases'][0])
            value = bad['cases'][0]['value']
            if change == 'missing_case':
                bad['cases'].pop()
            elif change == 'wrong_id':
                bad['cases'][0]['id'] = 'different'
            elif change == 'wrong_order':
                bad['cases'][0], bad['cases'][1] = bad['cases'][1], bad['cases'][0]
            elif change == 'wrong_kind':
                bad['kind'] = 'optional'
            elif change == 'wrong_input':
                bad['input'] = '{}'
            elif change == 'missing_round':
                value['rounds'].pop()
            elif change == 'missing_after_close':
                del value['rounds'][0]['after_close']
            elif change == 'missing_ids':
                del value['rounds'][0]['after']['teaql_id_space']
            elif change == 'missing_column':
                bad['cases'][populated_index] = copy.deepcopy(values['cases'][populated_index])
                del bad['cases'][populated_index]['value']['rounds'][0]['after']['priority_data'][0]['instant']
            elif change == 'wall_type':
                value['wall_millis'] = False
            elif change == 'system_wall':
                value['system_wall_millis'] += 1
            elif change == 'monotonic':
                value['monotonic_advances'] = False
            elif change == 'business_clock':
                value['rounds'][0]['business_millis'] = 0
            elif change == 'round_tick':
                value['rounds'][0]['wall_millis'] += 1
            else:
                del value['rounds'][0]['evidence']
            reject(lambda: module.observation_values(bad, raw, cases, 'required'))
        for change in ['missing', 'order', 'wall_type', 'mode', 'wrong_value', 'hidden_failure', 'hidden_negative_failure']:
            bad = dict(values)
            bad['boundaries'] = copy.deepcopy(values['boundaries'])
            if change == 'missing':
                bad['boundaries'].pop()
            elif change == 'order':
                bad['boundaries'][0], bad['boundaries'][1] = bad['boundaries'][1], bad['boundaries'][0]
            elif change == 'wall_type':
                bad['boundaries'][6]['wall_millis'] = False
            elif change == 'mode':
                bad['boundaries'][0]['mode'] = 'unknown'
            elif change == 'wrong_value':
                bad['boundaries'][2]['value'] = [0, 0]
            elif change == 'hidden_failure':
                bad['boundaries'][9]['failed'] = True
                bad['boundaries'][9]['value'] = None
            else:
                bad['boundaries'][0]['failed'] = False
                bad['boundaries'][0]['value'] = [-1001]
            reject(lambda: module.observation_values(bad, raw, cases, 'required'))
        for change in ['row', 'error', 'fix', 'binding', 'close', 'boundary']:
            bad = dict(oracle)
            bad['maintainer_probe'] = copy.deepcopy(oracle['maintainer_probe'])
            observed = bad['maintainer_probe']['observation']
            if change == 'boundary':
                observed['boundaries'][0]['failed'] = False
                observed['boundaries'][0]['value'] = [-1001]
            else:
                rounds = [r for case in observed['cases'] for r in case['value']['rounds']]
                if change == 'row':
                    next(r for r in rounds if r['after']['priority_data'])['after']['priority_data'][0]['instant'] = 123
                elif change == 'error':
                    rounds[0]['error'] = 'different'
                elif change == 'fix':
                    next(r for r in rounds if r['evidence'])['evidence'][0]['label'] = 'different'
                elif change == 'binding':
                    next(r for r in rounds if r['logs'])['logs'][0]['params'] = ['different']
                else:
                    next(r for r in rounds if r['after_close']['priority_data'])['after_close']['priority_data'].clear()
            reject(lambda: module.observations(bad, oracle, source))
        previous = module.CORPUS, module.CORPUS_SHA256
        with tempfile.TemporaryDirectory(prefix='teaql_temporal_controls_') as directory:
            path = Path(directory) / 'inputs.json'
            try:
                for change in ['old_expectations', 'missing_model', 'source_hash', 'model_hash',
                    'old_hash', 'clock_hash', 'missing_case', 'wall', 'business', 'tick']:
                    bad = job.strict_json(raw)
                    if change == 'old_expectations':
                        bad['historical_expected_results_used'] = True
                    elif change == 'missing_model':
                        bad['models'].pop()
                    elif change == 'source_hash':
                        bad['models'][0]['source_model_sha256'] = '0' * 64
                    elif change == 'model_hash':
                        bad['models'][0]['model_sha256'] = '0' * 64
                    elif change == 'old_hash':
                        bad['historical_input_sha256'] = '0' * 64
                    elif change == 'clock_hash':
                        bad['clock_source_sha256'] = '0' * 64
                    elif change == 'missing_case':
                        bad['cases'].pop()
                    else:
                        key = {'wall': 'wall_millis', 'business': 'business_millis', 'tick': 'tick_per_round'}[change]
                        bad['cases'][0]['input'][key] += 1
                    path.write_text(json.dumps(bad))
                    module.CORPUS, module.CORPUS_SHA256 = path, job.sha(path.read_bytes())
                    reject(lambda: module.fixtures('required'))
            finally:
                module.CORPUS, module.CORPUS_SHA256 = previous
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        declared_models=2, complete_current_runtime_models=1, complete_runtime_inputs=1728,
        epoch_boundaries=15, source_compiler_refusals=1, corruptions_rejected=rejected,
        whole_goal_complete=False)))


if __name__ == '__main__':
    main()
