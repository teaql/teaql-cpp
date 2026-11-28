"""Check complete current metadata inputs and reject corrupt source/runtime evidence."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import constant_metadata_oracle as direct
from run_generator_compiler import ROOT, BASE, load_worker


def main():
    job = load_worker()
    spec = importlib.util.spec_from_file_location('metadata_imported_controls', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    source = (ROOT / 'tests/parity/constant_metadata_8_2_0_original.rs').read_bytes()
    rejected = 0
    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError, ValueError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise RuntimeError('Corrupt constant metadata evidence was accepted')
    for module in [direct, imported]:
        pipeline = job.strict_json(module.FRONTEND.read_bytes())
        frontend = module.frontend_observations(pipeline)
        job.require(len(frontend) == 5, 'Keep all actual current frontend dispositions')
        for change in ['incomplete', 'missing', 'published', 'wrong_outcome', 'wrong_receipt']:
            bad = copy.deepcopy(pipeline)
            if change == 'incomplete':
                bad['complete'] = False
            elif change == 'missing':
                bad['cases'].pop()
            elif change == 'published':
                bad['cases'][0]['published_files'] = {'partial.hpp': '0' * 64}
            elif change == 'wrong_outcome':
                bad['cases'][0]['outcome'] = 'resolved'
            else:
                bad['cases'][0]['worker_sha256'] = '0' * 64
            reject(lambda: module.frontend_observations(bad))
        for kind in module.ORIGINALS:
            oracle = job.strict_json((BASE / f'm6_constant_metadata_{kind}_original_worker.json').read_bytes())
            module.observations(oracle, oracle, source)
        kind = 'no_candidates'
        raw, cases = module.fixtures(kind)
        oracle = job.strict_json((BASE / f'm6_constant_metadata_{kind}_original_worker.json').read_bytes())
        values = oracle['maintainer_probe']['observation']
        for key, value in [('complete', False), ('outcome', 'compiler_refusal'), ('model_sha256', '0' * 64),
            ('references_after', {}), ('original_sources_after', {}), ('owned_directory_removed', False),
            ('publication_directory_removed', False), ('maintenance_sqlite_observer', False)]:
            bad = dict(oracle)
            bad[key] = value
            reject(lambda: module.observations(bad, oracle, source))
        reject(lambda: module.observations(oracle, oracle, source + b'\n'))
        for change in ['missing_case', 'wrong_id', 'wrong_order', 'wrong_kind', 'wrong_input',
            'missing_round', 'missing_after_close', 'missing_ids', 'missing_expression', 'bad_bindings']:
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
                bad['kind'] = 'different'
            elif change == 'wrong_input':
                bad['input'] = '{}'
            elif change == 'missing_round':
                value['rounds'].pop()
            elif change == 'missing_after_close':
                del value['rounds'][0]['after_close']
            elif change == 'missing_ids':
                del value['rounds'][0]['after']['ids']
            elif change == 'missing_expression':
                del value['rounds'][0]['values'][0]['expression']
            else:
                value['rounds'][0]['logs'] = [dict(sql='different',params=None,comment=None,purpose=None,audit_as=None)]
            reject(lambda: module.observation_values(bad, raw, cases, kind))
        for change in ['row', 'error', 'binding']:
            bad = dict(oracle)
            bad['maintainer_probe'] = dict(oracle['maintainer_probe'])
            bad['maintainer_probe']['observation'] = copy.deepcopy(values)
            value = bad['maintainer_probe']['observation']['cases'][1]['value']['rounds'][0]
            if change == 'row':
                value['after']['status'][0]['code'] = 'different'
            elif change == 'error':
                value['error'] = 'different'
            else:
                value['logs'][0]['params'] = ['different']
            reject(lambda: module.observations(bad, oracle, source))
        previous = module.CORPUS, module.CORPUS_SHA256
        with tempfile.TemporaryDirectory(prefix='teaql_metadata_controls_') as directory:
            path = Path(directory) / 'inputs.json'
            try:
                for change in ['old_expectations', 'missing_model', 'source_hash', 'model_hash',
                    'group_kind', 'group_count', 'old_hash', 'missing_case', 'wrong_state']:
                    bad = job.strict_json(raw)
                    if change == 'old_expectations':
                        bad['historical_expected_results_used'] = True
                    elif change == 'missing_model':
                        bad['models'].pop()
                    elif change == 'source_hash':
                        bad['models'][0]['source_model_sha256'] = '0' * 64
                    elif change == 'model_hash':
                        bad['models'][0]['model_sha256'] = '0' * 64
                    elif change == 'group_kind':
                        bad['groups'][0]['kind'] = 'different'
                    elif change == 'group_count':
                        bad['groups'][0]['count'] = 95
                    elif change == 'old_hash':
                        bad['groups'][0]['historical_input_sha256'] = '0' * 64
                    elif change == 'missing_case':
                        bad['cases'].pop()
                    else:
                        bad['cases'][0]['input']['state'] = 'extra'
                    path.write_text(json.dumps(bad))
                    module.CORPUS, module.CORPUS_SHA256 = path, job.sha(path.read_bytes())
                    reject(lambda: module.fixtures(kind))
            finally:
                module.CORPUS, module.CORPUS_SHA256 = previous
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        declared_models=13, complete_current_runtime_models=8, complete_runtime_inputs=768,
        corruptions_rejected=rejected, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
