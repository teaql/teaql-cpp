"""Exercise current complete sample acceptance and unconditional rejection controls."""
import copy
import contextlib
import importlib.util
import io
import json
import os
from pathlib import Path
import sys
import tempfile

from run_generator_compiler import BASE, ROOT, load_worker
import generated_sample_fields_oracle as direct


def imported(path, name):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main():
    job = load_worker()
    other = imported(Path(direct.__file__), 'sample_fields_imported_controls')
    rejected = 0

    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError, ValueError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise RuntimeError('A corrupt sample contract was accepted')

    for module in [direct, other]:
        raw, cases = module.fixtures()
        source = (ROOT / 'tests/parity/generated_sample_fields_8_2_0_original.rs').read_bytes()
        for kind in module.ORIGINALS:
            oracle = job.strict_json((BASE / f'm6_generated_sample_fields_{kind}_original_worker.json').read_bytes())
            values = module.observations(oracle, oracle, source)
            for key,value in [('complete',False),('outcome','compiler_refusal'),
                ('owned_directory_removed',False),('publication_directory_removed',False),
                ('model_sha256','0'*64),('references_after',{}),('original_sources_after',{})]:
                bad = copy.deepcopy(oracle)
                bad[key] = value
                reject(lambda: module.observations(bad, oracle, source))
            bad = copy.deepcopy(oracle)
            bad['maintainer_probe']['source_sha256'] = '0'*64
            reject(lambda: module.observations(bad, oracle, source))
            reject(lambda: module.observations(oracle, oracle, source + b'\n'))
            for key,value in [('wall_millis',True),('wall_millis',0),
                ('system_wall_millis',0),('system_wall_millis',True),('monotonic_advances',False),
                ('monotonic_advances',1),('rounds',[])]:
                bad = copy.deepcopy(values)
                bad['cases'][0]['value'][key] = value
                reject(lambda: module.observation_values(bad,raw,cases,kind))
            for change in ['missing_case','reordered_cases','wrong_id','missing_table','transaction_open',
                           'missing_before','missing_report','false_success','wrong_kind','wrong_input']:
                bad = copy.deepcopy(values)
                round_value = bad['cases'][0]['value']['rounds'][0]
                if change == 'missing_case':
                    bad['cases'].pop()
                elif change == 'reordered_cases':
                    bad['cases'][0],bad['cases'][1] = bad['cases'][1],bad['cases'][0]
                elif change == 'wrong_id':
                    bad['cases'][0]['id'] = 'different'
                elif change == 'missing_table':
                    del round_value['after']['sample_record_data']
                elif change == 'transaction_open':
                    round_value['after']['autocommit'] = False
                elif change == 'missing_before':
                    del round_value['before']
                elif change == 'missing_report':
                    del round_value['report']
                elif change == 'false_success':
                    round_value['report'] = {'error':None}
                elif change == 'wrong_kind':
                    bad['kind'] = 'other'
                else:
                    bad['input'] = '{}'
                reject(lambda: module.observation_values(bad,raw,cases,kind))
            populated = next(index for index,row in enumerate(values['cases'])
                             if row['value']['rounds'][0]['after']['sample_record_data']) if kind=='temporal' else None
            if populated is not None:
                bad = copy.deepcopy(oracle)
                bad['maintainer_probe']['observation']['cases'][populated]['value']['rounds'][0]['after']['sample_record_data'][0]['recorded_at'] = 0
                reject(lambda: module.observations(bad,oracle,source))
            module.clock_binding(kind)

        boundary = job.strict_json(module.REFUSAL.read_bytes())
        module.source_boundary(boundary)
        for key,value in [('complete',False),('outcome','resolved'),('compiler_errors',[]),
            ('owned_directory_removed',False),('references_after',{}),('model_sha256','0'*64)]:
            bad = copy.deepcopy(boundary)
            bad[key] = value
            reject(lambda: module.source_boundary(bad))

        original_path,original_hash = module.CORPUS,module.CORPUS_SHA256
        with tempfile.TemporaryDirectory(prefix='teaql_sample_field_controls_') as directory:
            temporary = Path(directory)
            try:
                for change in ['old_expectations','missing_case','wrong_seed','wrong_clock','wrong_model',
                               'missing_source_model','missing_source_failure','wrong_clock_source']:
                    bad = job.strict_json(raw)
                    if change == 'old_expectations':
                        bad['historical_expected_results_used'] = True
                    elif change == 'missing_case':
                        bad['cases'].pop()
                    elif change == 'wrong_seed':
                        bad['cases'][0]['input']['seed'] = 13
                    elif change == 'wrong_clock':
                        bad['cases'][0]['input']['wall_millis'] = 13
                    elif change == 'wrong_model':
                        bad['models'][0]['model_sha256'] = '0'*64
                    elif change == 'missing_source_model':
                        bad['models'][0]['source_model_sha256'] = '0'*64
                    elif change == 'missing_source_failure':
                        bad['models'].pop()
                    else:
                        bad['clock_source_sha256'] = '0'*64
                    path = temporary / 'corpus.json'
                    path.write_text(json.dumps(bad))
                    module.CORPUS,module.CORPUS_SHA256 = path,job.sha(path.read_bytes())
                    reject(module.fixtures)
            finally:
                module.CORPUS,module.CORPUS_SHA256 = original_path,original_hash

            original_base,original_clocks = module.BASE,module.CLOCKS.copy()
            try:
                module.BASE = temporary
                kind = 'temporal'
                clock = job.strict_json((original_base / f'm6_generated_sample_fields_{kind}_original_clock.json').read_bytes())
                for key,value in [('complete',False),('owned_directory_removed',False),
                    ('owned_directory',str(temporary)),('clock_source_sha256','0'*64),
                    ('compiler_sha256','0'*64),('clock_binary_sha256','0'*64),
                    ('driver_source','different'),('steps',[])]:
                    bad = copy.deepcopy(clock)
                    bad[key] = value
                    path = temporary / f'm6_generated_sample_fields_{kind}_original_clock.json'
                    path.write_text(json.dumps(bad))
                    module.CLOCKS[kind] = job.sha(path.read_bytes())
                    reject(lambda: module.clock_binding(kind))
            finally:
                module.BASE,module.CLOCKS = original_base,original_clocks

    wrapper = imported(ROOT / 'tests/migration_8_2_0/run_sample_clock_probe.py', 'sample_clock_imported_controls')
    workflow = imported(ROOT / 'tests/migration_8_2_0/run_generated_workflow.py', 'sample_workflow_imported_controls')
    with tempfile.TemporaryDirectory(prefix='teaql_sample_clock_controls_') as directory:
        path = Path(directory) / 'valid.json'
        saved_argv = sys.argv
        try:
            child = "import os,time; os.environ['TEAQL_TEST_SAMPLE_WALL_MILLIS']='1735689600123'; value=time.time_ns()//1000000; print(value); raise SystemExit(value!=1735689600123)"
            sys.argv = ['clock', '--receipt', str(path), '--', sys.executable, '-c', child]
            with contextlib.redirect_stdout(io.StringIO()):
                wrapper.main()
            receipt = job.strict_json(path.read_bytes())
            job.require(receipt['complete'] is True and receipt['owned_directory_removed'] is True,
                        'Require actual imported clock execution and cleanup')
            reject(wrapper.main)
            sys.argv = ['clock','--receipt',str(Path(directory)/'missing.json')]
            reject(wrapper.main)
            sys.argv = ['clock','--receipt',str(Path(directory)/'environment.json'),'--',sys.executable,'-V']
            for name,value in [('LD_PRELOAD','unexpected'),('TEAQL_TEST_SAMPLE_WALL_MILLIS','1')]:
                previous = os.environ.get(name)
                try:
                    os.environ[name] = value
                    reject(wrapper.main)
                finally:
                    if previous is None:
                        os.environ.pop(name,None)
                    else:
                        os.environ[name] = previous
            outside = Path(directory) / 'outside.hpp'
            outside.write_text('// Owned rejection fixture\n')
            for support in [outside, ROOT, ROOT / 'tests/migration_8_2_0/missing_sample_observer.hpp']:
                sys.argv = ['workflow','--generation',str(BASE/'m6_generated_sample_fields_temporal_emission.json'),
                    '--generated',str(BASE/'m6_generated_sample_fields_temporal_replayed_cpp'),
                    '--source',str(ROOT/'tests/parity/generated_sample_fields_temporal_8_2_0_probe.cpp'),
                    '--receipt',str(Path(directory)/'invalid_workflow.json'),'--expected','unused',
                    '--support-source',str(support)]
                reject(workflow.main)
        finally:
            sys.argv = saved_argv
    print(json.dumps(dict(optimized=bool(sys.flags.optimize),direct_and_imported=True,
        complete_cases=85,corruptions_rejected=rejected,actual_quoted_json_source_failure=True,
        imported_clock_wrapper_executed=True,clock_binary_sha256=receipt['clock_binary_sha256'],
        control_clock_bytes_removed=receipt['clock_binary_bytes_removed'],whole_goal_complete=False)))


if __name__ == '__main__':
    main()
