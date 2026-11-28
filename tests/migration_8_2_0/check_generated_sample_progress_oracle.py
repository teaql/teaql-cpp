"""Qualify inherited sample/progress evidence under direct and imported validators."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_sample_progress_oracle as direct
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    spec = importlib.util.spec_from_file_location('sample_progress_imported_controls', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    oracle = job.strict_json(direct.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/generated_sample_progress_8_2_0_original.rs').read_bytes()
    rejected = 0
    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError, ValueError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise RuntimeError('Corrupt inherited sample/progress evidence was accepted')

    for module in [direct, imported]:
        raw, cases = module.fixtures()
        values = module.raw_observations(oracle, oracle, source)
        native = module.observations(oracle, oracle, source)
        for original, adapted in zip(values['cases'], native['cases']):
            job.require(original['value']['outcome'] == adapted['value']['outcome']
                and adapted['value']['messages'] == [r['message'] for r in original['value']['records']],
                'Adapt only validated facade metadata and preserve the complete message and operation outcome')
        for key, value in [('complete', False), ('outcome', 'compiler_refusal'), ('references_after', {}),
            ('original_sources_after', {}), ('owned_directory_removed', False),
            ('publication_directory_removed', False), ('model_sha256', '0' * 64)]:
            bad = dict(oracle)
            bad[key] = value
            reject(lambda: module.observations(bad, oracle, source))
        reject(lambda: module.observations(oracle, oracle, source + b'\n'))
        for change in ['no_log', 'no_sqlite', 'wrong_worker', 'artifact_count', 'artifact_hash',
            'missing_alias', 'wrong_alias', 'compile_failed']:
            bad = dict(oracle)
            if change == 'no_log':
                bad['maintenance_log_observer'] = False
            elif change == 'no_sqlite':
                bad['maintenance_sqlite_observer'] = 1
            elif change == 'wrong_worker':
                bad['worker_sha256'] = '0' * 64
            elif change in ['artifact_count', 'artifact_hash']:
                bad['maintainer_probe'] = dict(oracle['maintainer_probe'])
                bad['maintainer_probe']['artifacts'] = dict(oracle['maintainer_probe']['artifacts'])
                if change == 'artifact_count':
                    bad['maintainer_probe']['artifacts'].popitem()
                else:
                    name = next(iter(bad['maintainer_probe']['artifacts']))
                    bad['maintainer_probe']['artifacts'][name] = 'invalid'
            else:
                bad['steps'] = copy.deepcopy(oracle['steps'])
                step = next(s for s in bad['steps'] if s['label'] == 'maintainer_probe_compile')
                if change == 'compile_failed':
                    step['exit_code'] = 1
                else:
                    index = step['command'].index('--extern')
                    if change == 'missing_alias':
                        del step['command'][index:index + 2]
                    else:
                        step['command'][index + 1] = 'invented=' + step['command'][index + 1].split('=', 1)[1]
            reject(lambda: module.compiler_inputs(bad))
        for change in ['missing_case', 'wrong_id', 'wrong_order', 'wrong_input', 'missing_schema',
            'missing_round', 'missing_ids', 'transaction_open', 'missing_trace', 'bad_bindings',
            'false_report_success', 'wrong_level', 'wrong_target', 'wrong_message_type', 'disabled_message']:
            bad = dict(values)
            bad['cases'] = list(values['cases'])
            index = next(i for i, case in enumerate(cases) if case['input'].get('enabled')) if change.startswith('wrong_') and change in ['wrong_level', 'wrong_target', 'wrong_message_type'] else 0
            bad['cases'][index] = copy.deepcopy(bad['cases'][index])
            value = bad['cases'][index]['value']
            outcome = value['outcome']
            if change == 'missing_case':
                bad['cases'].pop()
            elif change == 'wrong_id':
                bad['cases'][0]['id'] = 'different'
            elif change == 'wrong_order':
                bad['cases'][0], bad['cases'][1] = bad['cases'][1], bad['cases'][0]
            elif change == 'wrong_input':
                bad['input'] = '{}'
            elif change == 'missing_schema':
                del outcome['schema_error']
            elif change == 'missing_round':
                outcome['rounds'].pop()
            elif change == 'missing_ids':
                del outcome['rounds'][0]['after']['ids']
            elif change == 'transaction_open':
                outcome['rounds'][0]['after']['autocommit'] = False
            elif change == 'missing_trace':
                del outcome['rounds'][0]['logs'][0]['trace_chain']
            elif change == 'bad_bindings':
                outcome['rounds'][0]['logs'][0]['params'] = None
            elif change == 'false_report_success':
                outcome['rounds'][0]['report'] = {'error': None}
            elif change == 'wrong_level':
                value['records'][0]['level'] = 'DEBUG'
            elif change == 'wrong_target':
                value['records'][0]['target'] = 'invented::sample_data'
            elif change == 'wrong_message_type':
                value['records'][0]['message'] = 1
            else:
                value['records'].append(dict(level='INFO', target=module.TARGET, message='invented'))
            reject(lambda: module.observation_values(bad, raw, cases))
        for change in ['row', 'binding', 'error', 'message_order']:
            bad = dict(oracle)
            bad['maintainer_probe'] = dict(oracle['maintainer_probe'])
            bad['maintainer_probe']['observation'] = copy.deepcopy(values)
            value = bad['maintainer_probe']['observation']['cases'][0]['value']
            round_value = value['outcome']['rounds'][0]
            if change == 'row':
                round_value['after']['school'][0]['name'] = 'different'
            elif change == 'binding':
                round_value['logs'][0]['params'] = ['different']
            elif change == 'error':
                round_value['report'] = {'error': 'different'}
            else:
                logged = next(c['value']['records'] for c in bad['maintainer_probe']['observation']['cases'] if c['value']['records'])
                logged[0], logged[1] = logged[1], logged[0]
            reject(lambda: module.observations(bad, oracle, source))
        previous = module.CORPUS, module.CORPUS_SHA256
        with tempfile.TemporaryDirectory(prefix='teaql_sample_progress_controls_') as directory:
            path = Path(directory) / 'inputs.json'
            try:
                for change in ['historical_expectations', 'group_count', 'historical_hash', 'missing_case',
                    'wrong_scale', 'wrong_module', 'wrong_model_hash', 'source_model_hash']:
                    bad = job.strict_json(raw)
                    if change == 'historical_expectations':
                        bad['historical_expected_results_used'] = True
                    elif change == 'group_count':
                        bad['groups'][0]['count'] = 91
                    elif change == 'historical_hash':
                        bad['groups'][0]['historical_input_sha256'] = '0' * 64
                    elif change == 'missing_case':
                        bad['cases'].pop()
                    elif change == 'wrong_scale':
                        bad['cases'][0]['input']['scale'] = 'Medium'
                    elif change == 'wrong_module':
                        bad['cases'][0]['input']['module'] = 'combined'
                    else:
                        bad['model_sha256' if change == 'wrong_model_hash' else 'source_model_sha256'] = '0' * 64
                    path.write_text(json.dumps(bad))
                    module.CORPUS, module.CORPUS_SHA256 = path, job.sha(path.read_bytes())
                    reject(module.fixtures)
            finally:
                module.CORPUS, module.CORPUS_SHA256 = previous
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        complete_inputs=132, original_info_messages=231, corruptions_rejected=rejected,
        original_artifacts=7, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
