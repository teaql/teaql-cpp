"""Check complete topology acceptance and reject corrupt source/input/outcome evidence."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import constant_topology_oracle as direct
from run_generator_compiler import ROOT, BASE, load_worker


def main():
    job = load_worker()
    spec = importlib.util.spec_from_file_location('topology_imported_controls', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    rejected = 0
    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError, ValueError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise RuntimeError('Corrupt topology evidence was accepted')

    for module in [direct, imported]:
        for kind in module.ORIGINALS:
            oracle = job.strict_json((BASE / f'm6_constant_topology_{kind}_original_worker.json').read_bytes())
            variant = 'constant_topology_self_8_2_0_original.rs' if kind in ['self_reference', 'self_reference_required'] else 'constant_topology_8_2_0_original.rs'
            source = (ROOT / 'tests/parity' / variant).read_bytes()
            module.observations(oracle, oracle, source)
        raw, cases = module.fixtures('ordered')
        oracle = job.strict_json((BASE / 'm6_constant_topology_ordered_original_worker.json').read_bytes())
        source = (ROOT / 'tests/parity/constant_topology_8_2_0_original.rs').read_bytes()
        for key, value in [('complete', False), ('outcome', 'compiler_refusal'),
            ('owned_directory_removed', False), ('publication_directory_removed', False),
            ('references_after', {}), ('original_sources_after', {}), ('model_sha256', '0' * 64),
            ('maintenance_sqlite_observer', False)]:
            bad = dict(oracle)
            bad[key] = value
            reject(lambda: module.observations(bad, oracle, source))
        reject(lambda: module.observations(oracle, oracle, source + b'\n'))
        values = oracle['maintainer_probe']['observation']
        adapted = module.native_observations(values)
        job.require(module.canonical(values) != module.canonical(adapted),
                    'Exercise the actual declared language-native diagnostic and operation spellings')
        reject(lambda: module.native_observations(adapted))
        for change in ['unknown_call', 'already_native', 'already_native_operation']:
            bad = copy.deepcopy(values)
            if change == 'already_native_operation':
                hook = next(hook for case in bad['cases'] for hook in case['value']['hooks']
                    if hook['kind'] == 'select' and 'select_category_with' in hook['query'])
                hook['query'] = hook['query'].replace('select_category_with', 'selectCategoryWith')
            else:
                expression = next(row['category'] for case in bad['cases']
                    for round_value in case['value']['rounds'] for row in round_value['values']
                    if row['category']['state'] == 'NotLoaded')
                replacement = 'guess_code()' if change == 'unknown_call' else 'getCode()'
                expression['wire']['originalExpression'] = expression['wire']['originalExpression'].replace('get_code()', replacement)
            reject(lambda: module.native_observations(bad))
        untouched = copy.deepcopy(values)
        untouched['cases'][0]['value']['rounds'][0]['values'][0]['code'] = 'get_category().get_code().try_eval()'
        preserved = module.native_observations(untouched)
        job.require(preserved['cases'][0]['value']['rounds'][0]['values'][0]['code'] ==
                    untouched['cases'][0]['value']['rounds'][0]['values'][0]['code'],
                    'Never translate a business value that resembles API text')
        for change in ['missing_case', 'wrong_order', 'wrong_id', 'wrong_kind', 'wrong_input',
            'missing_round', 'missing_after_close', 'missing_ids', 'missing_query_error',
            'missing_hooks', 'missing_expression', 'missing_wire', 'invalid_state', 'invalid_logs']:
            bad = dict(values)
            bad['cases'] = list(values['cases'])
            bad['cases'][0] = copy.deepcopy(bad['cases'][0])
            value = bad['cases'][0]['value']
            round_value = value['rounds'][0]
            if change == 'missing_case':
                bad['cases'].pop()
            elif change == 'wrong_order':
                bad['cases'][0], bad['cases'][1] = bad['cases'][1], bad['cases'][0]
            elif change == 'wrong_id':
                bad['cases'][0]['id'] = 'different'
            elif change == 'wrong_kind':
                bad['kind'] = 'different'
            elif change == 'wrong_input':
                bad['input'] = '{}'
            elif change == 'missing_round':
                value['rounds'].pop()
            elif change == 'missing_after_close':
                del round_value['after_close']
            elif change == 'missing_ids':
                del round_value['after']['ids']
            elif change == 'missing_query_error':
                del round_value['query_error']
            elif change == 'missing_hooks':
                del value['hooks']
            elif change == 'missing_expression':
                del round_value['values'][0]['expression']
            elif change == 'missing_wire':
                del round_value['values'][0]['category']['wire']
            elif change == 'invalid_state':
                round_value['values'][0]['category']['state'] = 'Present'
            else:
                round_value['logs'] = None
            reject(lambda: module.observation_values(bad, raw, cases, 'ordered'))
        for change in ['stored_row', 'binding', 'error', 'callback']:
            bad = copy.deepcopy(oracle)
            value = bad['maintainer_probe']['observation']['cases'][1]['value']
            round_value = value['rounds'][0]
            if change == 'stored_row':
                round_value['after']['category'][0]['code'] = 'changed'
            elif change == 'binding':
                round_value['logs'][0]['params'] = ['changed']
            elif change == 'error':
                round_value['error'] = 'different'
            else:
                value['hooks'].append({'kind': 'invented'})
            reject(lambda: module.observations(bad, oracle, source))
        previous = module.CORPUS, module.CORPUS_SHA256
        with tempfile.TemporaryDirectory(prefix='teaql_topology_controls_') as directory:
            path = Path(directory) / 'corpus.json'
            try:
                for change in ['historical_expectations', 'missing_model', 'wrong_model_hash',
                    'source_model_hash', 'group_kind', 'group_count', 'old_input_hash',
                    'missing_case', 'wrong_module', 'wrong_rounds']:
                    bad = job.strict_json(raw)
                    if change == 'historical_expectations':
                        bad['historical_expected_results_used'] = True
                    elif change == 'missing_model':
                        bad['models'].pop()
                    elif change == 'wrong_model_hash':
                        bad['models'][0]['model_sha256'] = '0' * 64
                    elif change == 'source_model_hash':
                        bad['models'][0]['source_model_sha256'] = '0' * 64
                    elif change == 'group_kind':
                        bad['groups'][0]['kind'] = 'reversed'
                    elif change == 'group_count':
                        bad['groups'][0]['count'] = 95
                    elif change == 'old_input_hash':
                        bad['groups'][0]['historical_input_sha256'] = '0' * 64
                    elif change == 'missing_case':
                        bad['cases'].pop()
                    elif change == 'wrong_module':
                        bad['cases'][0]['input']['module'] = 'combined'
                    else:
                        bad['cases'][0]['input']['rounds'] = 3
                    path.write_text(json.dumps(bad))
                    module.CORPUS, module.CORPUS_SHA256 = path, job.sha(path.read_bytes())
                    reject(lambda: module.fixtures('ordered'))
            finally:
                module.CORPUS, module.CORPUS_SHA256 = previous
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        qualified_originals=list(direct.ORIGINALS), corruptions_rejected=rejected,
        complete_historical_inputs=3360, optional_inputs=192, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
