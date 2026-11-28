"""Qualify complete identity inputs and source refusals under ordinary and -O Python."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import constant_id_oracle as direct
from run_generator_compiler import ROOT, BASE, load_worker


def main():
    job = load_worker()
    spec = importlib.util.spec_from_file_location('identity_imported_controls', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    source = (ROOT / 'tests/parity/constant_id_8_2_0_original.rs').read_bytes()
    rejected = 0

    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError, ValueError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise RuntimeError('Corrupt constant identity evidence was accepted')

    for module in [direct, imported]:
        pipeline = job.strict_json(module.FRONTEND.read_bytes())
        job.require(len(module.frontend_observations(pipeline)) == 3,
                    'Retain all actual negative and duplicate source refusals')
        for change in ['incomplete', 'missing', 'published', 'outcome', 'receipt']:
            bad = copy.deepcopy(pipeline)
            if change == 'incomplete':
                bad['complete'] = False
            elif change == 'missing':
                bad['cases'].pop()
            elif change == 'published':
                bad['cases'][0]['published_files'] = {'partial.hpp': '0' * 64}
            elif change == 'outcome':
                bad['cases'][0]['outcome'] = 'resolved'
            else:
                bad['cases'][0]['worker_sha256'] = '0' * 64
            reject(lambda: module.frontend_observations(bad))
        for kind in module.ORIGINALS:
            oracle = job.strict_json((BASE / f'm6_constant_id_{kind}_original_worker.json').read_bytes())
            module.observations(oracle, oracle, source)
        kind = 'positive'
        raw, cases = module.fixtures(kind)
        oracle = job.strict_json((BASE / f'm6_constant_id_{kind}_original_worker.json').read_bytes())
        values = oracle['maintainer_probe']['observation']
        for key, value in [('complete', False), ('outcome', 'compiler_refusal'),
            ('model_sha256', '0' * 64), ('references_after', {}),
            ('original_sources_after', {}), ('owned_directory_removed', False),
            ('publication_directory_removed', False), ('maintenance_sqlite_observer', False)]:
            bad = dict(oracle)
            bad[key] = value
            reject(lambda: module.observations(bad, oracle, source))
        reject(lambda: module.observations(oracle, oracle, source + b'\n'))
        for change in ['artifact_count', 'artifact_hash', 'mode', 'compile_failure', 'missing_extern', 'duplicate_alias']:
            bad = copy.deepcopy(oracle)
            artifacts = bad['maintainer_probe']['artifacts']
            step = next(step for step in bad['steps'] if step['label'] == 'maintainer_probe_compile')
            if change == 'artifact_count':
                artifacts.pop(next(iter(artifacts)))
            elif change == 'artifact_hash':
                artifacts[next(iter(artifacts))] = 'invalid'
            elif change == 'mode':
                bad['maintenance_sqlite_observer'] = False
            elif change == 'compile_failure':
                step['exit_code'] = 1
            elif change == 'missing_extern':
                index = step['command'].index('--extern')
                del step['command'][index:index + 2]
            else:
                indices = [i + 1 for i, value in enumerate(step['command']) if value == '--extern']
                step['command'][indices[1]] = step['command'][indices[0]]
            reject(lambda: module.compiler_inputs(bad))
        for change in ['missing_case', 'wrong_id', 'wrong_order', 'wrong_kind', 'wrong_input',
            'missing_round', 'missing_after_close', 'missing_ids', 'missing_column', 'warmup_type', 'root_type']:
            bad = copy.deepcopy(values)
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
            elif change == 'missing_column':
                del value['rounds'][0]['after']['status'][0]['id']
            elif change == 'warmup_type':
                value['warmup_error'] = []
            else:
                value['rounds'][0]['root'] = True
            reject(lambda: module.observation_values(bad, raw, cases, kind))
        for change in ['row', 'error', 'root', 'post_close']:
            bad = copy.deepcopy(oracle)
            value = bad['maintainer_probe']['observation']['cases'][0]['value']['rounds'][0]
            if change == 'row':
                value['after']['status'][0]['id'] = 999
            elif change == 'error':
                value['error'] = 'different'
            elif change == 'root':
                value['root'] = 999
            else:
                value['after_close']['status'].clear()
            reject(lambda: module.observations(bad, oracle, source))
        previous = module.CORPUS, module.CORPUS_SHA256
        with tempfile.TemporaryDirectory(prefix='teaql_identity_controls_') as directory:
            path = Path(directory) / 'inputs.json'
            try:
                for change in ['old_expectations', 'missing_model', 'source_hash', 'model_hash',
                    'old_hash', 'missing_case', 'wrong_state', 'wrong_rounds']:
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
                    elif change == 'missing_case':
                        bad['cases'].pop()
                    elif change == 'wrong_state':
                        bad['cases'][0]['input']['state'] = 'different'
                    else:
                        bad['cases'][0]['input']['rounds'] = 99
                    path.write_text(json.dumps(bad))
                    module.CORPUS, module.CORPUS_SHA256 = path, job.sha(path.read_bytes())
                    reject(lambda: module.fixtures(kind))
            finally:
                module.CORPUS, module.CORPUS_SHA256 = previous
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        declared_models=10, complete_current_runtime_models=7, complete_runtime_inputs=504,
        corruptions_rejected=rejected, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
