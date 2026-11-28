"""Check complete configured-type acceptance, compiler capability and generation inputs."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_sample_types_oracle as direct
import run_generated_workflow as workflow
import run_generator_compiler as compiler
import sample_log_context_sources as source_scope
from run_generator_compiler import ROOT, BASE, load_worker


def main():
    job = load_worker()
    spec = importlib.util.spec_from_file_location('sample_types_imported_controls', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    rejected = 0

    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError,ValueError,KeyError,TypeError,IndexError):
            rejected += 1
        else:
            raise RuntimeError('Corrupt configured-type evidence was accepted')

    source = (ROOT/'tests/parity/generated_sample_types_8_2_0_original.rs').read_bytes()
    for module in [direct,imported]:
        raw,cases = module.fixtures()
        for kind in module.ORIGINALS:
            path = BASE/f'm6_generated_sample_types_{kind}_sqlite_original_worker.json'
            oracle = job.strict_json(path.read_bytes())
            module.observations(oracle,oracle,source)
            for key,value in [('model_sha256','0'*64),('maintenance_sqlite_observer',False)]:
                bad = dict(oracle)
                bad[key] = value
                reject(lambda:module.observations(bad,oracle,source))

        kind = 'equivalent_integer'
        oracle = job.strict_json((BASE/f'm6_generated_sample_types_{kind}_sqlite_original_worker.json').read_bytes())
        values = oracle['maintainer_probe']['observation']
        for key,value in [('complete',False),('outcome','compiler_refusal'),('owned_directory_removed',False),
            ('publication_directory_removed',False),('references_after',{}),('original_sources_after',{})]:
            bad = dict(oracle)
            bad[key] = value
            reject(lambda:module.observations(bad,oracle,source))
        reject(lambda:module.observations(oracle,oracle,source+b'\n'))
        for change in ['capability','worker','artifact_count','artifact_hash','missing_alias','wrong_alias','compile_exit']:
            bad = copy.deepcopy(oracle)
            if change == 'capability':
                bad['maintenance_sqlite_observer'] = 1
            elif change == 'worker':
                bad['worker_sha256'] = '0'*64
            elif change == 'artifact_count':
                bad['maintainer_probe']['artifacts'].popitem()
            elif change == 'artifact_hash':
                key = next(iter(bad['maintainer_probe']['artifacts']))
                bad['maintainer_probe']['artifacts'][key] = 'invalid'
            else:
                step = next(s for s in bad['steps'] if s['label']=='maintainer_probe_compile')
                if change == 'compile_exit':
                    step['exit_code'] = 1
                else:
                    index = step['command'].index('--extern')
                    if change == 'missing_alias':
                        del step['command'][index:index+2]
                    else:
                        step['command'][index+1] = 'untrusted='+step['command'][index+1].split('=',1)[1]
            reject(lambda:module.compiler_inputs(bad))
        for change in ['missing_case','wrong_order','wrong_id','missing_schema','wrong_kind','wrong_input',
            'missing_round','transaction_open','missing_table','missing_rows','false_success','missing_trace','bad_params']:
            bad = copy.deepcopy(values)
            value = bad['cases'][0]['value']
            if change == 'missing_case':
                bad['cases'].pop()
            elif change == 'wrong_order':
                bad['cases'][0],bad['cases'][1] = bad['cases'][1],bad['cases'][0]
            elif change == 'wrong_id':
                bad['cases'][0]['id'] = 'wrong'
            elif change == 'missing_schema':
                del value['schema_stored']
            elif change == 'wrong_kind':
                bad['kind'] = 'different'
            elif change == 'wrong_input':
                bad['input'] = '{}'
            elif change == 'missing_round':
                value['rounds'].pop()
            elif change == 'transaction_open':
                value['rounds'][0]['after']['autocommit'] = False
            elif change == 'missing_table':
                del value['rounds'][0]['before']['priority_data']
            elif change == 'missing_rows':
                del value['schema_stored']['platform_data']['rows']
            elif change == 'false_success':
                value['rounds'][0]['report'] = {'error':None}
            elif change == 'missing_trace':
                del value['rounds'][0]['logs'][0]['trace_chain']
            else:
                value['rounds'][0]['logs'][0]['params'] = None
            reject(lambda:module.observation_values(bad,raw,cases,kind))
        for change in ['row','binding','error']:
            bad = copy.deepcopy(oracle)
            rounds = bad['maintainer_probe']['observation']['cases'][0]['value']['rounds']
            if change == 'row':
                rounds[0]['after']['sample_item_data']['rows'][0]['value'] = 'changed'
            elif change == 'binding':
                rounds[0]['logs'][0]['params'] = ['changed']
            else:
                rounds[0]['report'] = {'error':'different'}
            reject(lambda:module.observations(bad,oracle,source))

        old_path,old_hash = module.CORPUS,module.CORPUS_SHA256
        with tempfile.TemporaryDirectory(prefix='teaql_sample_types_controls_') as directory:
            path = Path(directory)/'cases.json'
            try:
                for change in ['old_expectations','old_input_hash','missing_case','wrong_seed','wrong_module',
                    'missing_model','model_hash','source_model_hash','wrong_order']:
                    bad = job.strict_json(raw)
                    if change == 'old_expectations':
                        bad['historical_expected_results_used'] = True
                    elif change == 'old_input_hash':
                        bad['historical_input_sha256'] = '0'*64
                    elif change == 'missing_case':
                        bad['cases'].pop()
                    elif change == 'wrong_seed':
                        bad['cases'][0]['input']['seed'] = 17
                    elif change == 'wrong_module':
                        bad['cases'][0]['input']['module'] = 'combined'
                    elif change == 'missing_model':
                        bad['models'].pop()
                    elif change == 'model_hash':
                        bad['models'][0]['model_sha256'] = '0'*64
                    elif change == 'source_model_hash':
                        bad['models'][0]['source_model_sha256'] = '0'*64
                    else:
                        bad['models'][0],bad['models'][1] = bad['models'][1],bad['models'][0]
                    path.write_text(json.dumps(bad))
                    module.CORPUS,module.CORPUS_SHA256 = path,job.sha(path.read_bytes())
                    reject(module.fixtures)
            finally:
                module.CORPUS,module.CORPUS_SHA256 = old_path,old_hash

    with tempfile.TemporaryDirectory(prefix='teaql_sample_types_generation_controls_') as directory:
        path = Path(directory)/'generation.json'
        original_path = BASE/'m6_generated_sample_types_equivalent_integer_sqlite_original.json'
        parent = job.strict_json(original_path.read_bytes())
        workflow.generation_reference(original_path,parent)
        for key,value in [('complete',False),('model_sha256','0'*64),
            ('worker_receipt_sha256','0'*64),('generated_sources',{}),('worker_sha256','0'*64)]:
            bad = copy.deepcopy(parent)
            bad[key] = value
            path.write_text(json.dumps(bad))
            reject(lambda:workflow.generation_reference(path,bad))
        old_replay = BASE/'m6_generated_sample_fields_temporal_emission.json'
        replay = job.strict_json(old_replay.read_bytes())
        workflow.generation_reference(old_replay,replay)
        bad = dict(replay,reference_sha256='0'*64)
        reject(lambda:workflow.generation_reference(old_replay,bad))
        saved = sys.argv
        try:
            common = ['compiler','--model',parent['model'],'--receipt',str(Path(directory)/'unused.json'),
                '--output',str(Path(directory)/'unused'),'--maintainer-sqlite']
            for extra in [[],['--maintainer-probe',str(ROOT/'tests/parity/generated_sample_types_8_2_0_original.rs'),'--through-service'],
                ['--maintainer-probe',str(ROOT/'tests/parity/generated_sample_types_8_2_0_original.rs'),'--maintainer-private-tests']]:
                sys.argv = common+extra
                reject(compiler.main)
        finally:
            sys.argv = saved
    spec = importlib.util.spec_from_file_location('sample_log_context_imported_controls',source_scope.__file__)
    imported_scope = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported_scope)
    for scope in [source_scope,imported_scope]:
        previous,_,_ = scope.parent.expected_sources()
        before = job.strict_json(scope.PREDECESSOR.read_bytes())
        candidate = job.strict_json(scope.CANDIDATE.read_bytes())
        job.require(scope.transition(before,candidate,previous) == scope.current_sources(),
                    'Require the exact complete current runtime source transition')
        for change in ['previous','parent','preimage_members','preimage_body','preimage_hash',
            'accepted_inventory','accepted_candidate','missing_owner','extra_owner','unreviewed_owner',
            'modified_members','duplicate_modified','added_owner','complete_goal']:
            bad_before,bad_candidate = copy.deepcopy(before),copy.deepcopy(candidate)
            if change == 'previous':
                bad_before['production_sha256'] = {}
            elif change == 'parent':
                bad_before['parent_candidate_sha256'] = '0'*64
            elif change == 'preimage_members':
                bad_before['preimages'].popitem()
            elif change in ['preimage_body','preimage_hash']:
                item = next(iter(bad_before['preimages'].values()))
                item['gzip_base64' if change=='preimage_body' else 'sha256'] = 'invalid'
            elif change == 'accepted_inventory':
                bad_before['semantic_acceptance_of_future_changes'] = True
            elif change == 'accepted_candidate':
                bad_candidate['semantic_acceptance'] = True
            elif change == 'missing_owner':
                bad_candidate['production_sha256'].popitem()
            elif change == 'extra_owner':
                bad_candidate['production_sha256']['extra.cpp'] = '0'*64
            elif change == 'unreviewed_owner':
                name = next(name for name in previous if name not in scope.MODIFIED)
                bad_candidate['production_sha256'][name] = '0'*64
            elif change == 'modified_members':
                bad_candidate['production_modified'].pop()
            elif change == 'duplicate_modified':
                bad_candidate['production_modified'].append(bad_candidate['production_modified'][0])
            elif change == 'added_owner':
                bad_candidate['production_added'] = ['extra.cpp']
            else:
                bad_candidate['whole_goal_complete'] = True
            reject(lambda:scope.transition(bad_before,bad_candidate,previous))
    print(json.dumps(dict(optimized=bool(sys.flags.optimize),direct_and_imported=True,
        complete_cases=360,corruptions_rejected=rejected,six_original_sqlite_artifacts=True,
        direct_generation_and_retained_replay=True,complete_runtime_owner_transition=True,
        whole_goal_complete=False)))


if __name__ == '__main__':
    main()
