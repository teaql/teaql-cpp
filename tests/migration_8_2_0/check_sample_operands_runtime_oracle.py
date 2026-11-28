"""Exercise complete operand runtime evidence and native diagnostic spellings."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import sample_operands_runtime_oracle as direct
import generated_query_observation_sources as source_guard
from run_generator_compiler import ROOT, BASE, load_worker


def main():
    job = load_worker()
    spec = importlib.util.spec_from_file_location('sample_operands_runtime_imported_controls', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    source = (ROOT / 'tests/parity/sample_operands_runtime_8_2_0_original.rs').read_bytes()
    accepted = 0
    rejected = 0

    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError, ValueError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise RuntimeError('Corrupt current operand runtime evidence was accepted')

    for module in [direct, imported]:
        raw, cases = module.fixtures()
        for kind in module.ORIGINALS:
            oracle = job.strict_json((BASE / f'm6_sample_operands_{kind}_runtime_schema_original_worker.json').read_bytes())
            values = module.observations(oracle, oracle, source)
            native = module.cpp_observations(oracle, oracle, source)
            job.require(len(values['cases']) == len(native['cases']) == (96 if kind == 'bool_required' else 112),
                        'Admit both complete raw and explicit native-spelling observations')
            accepted += 2
            for key, value in [('complete', False), ('outcome', 'compiler_refusal'),
                ('model_sha256', '0' * 64), ('references_after', {}), ('original_sources_after', {}),
                ('owned_directory_removed', False), ('publication_directory_removed', False),
                ('maintenance_sqlite_observer', False)]:
                bad = dict(oracle)
                bad[key] = value
                reject(lambda: module.observations(bad, oracle, source))
            reject(lambda: module.observations(oracle, oracle, source + b'\n'))
            for label in ['observer_compile', 'configuration_observer_compile', 'scalar_observer_compile',
                          'native_metadata_observer_compile', 'maintainer_probe_compile']:
                bad = dict(oracle, steps=copy.deepcopy(oracle['steps']))
                command = next(step for step in bad['steps'] if step['label'] == label)['command']
                command[command.index('--extern') + 1] = 'unrelated=/tmp/unbound.rlib'
                reject(lambda: module.compiler_inputs(bad))
            for change in ['missing', 'identity', 'order', 'kind', 'input', 'operation', 'close',
                           'table', 'transaction', 'audit', 'sql_field', 'sql_params']:
                bad = dict(values, cases=list(values['cases']))
                bad['cases'][0] = copy.deepcopy(bad['cases'][0])
                value = bad['cases'][0]['value']
                if change == 'missing':
                    bad['cases'].pop()
                elif change == 'identity':
                    bad['cases'][0]['id'] = 'unqualified'
                elif change == 'order':
                    bad['cases'][0], bad['cases'][1] = bad['cases'][1], bad['cases'][0]
                elif change == 'kind':
                    bad['kind'] = 'cross_required'
                elif change == 'input':
                    bad['input'] = '{}'
                elif change == 'operation':
                    value['operations'].pop()
                elif change == 'close':
                    del value['after_close']
                elif change == 'table':
                    del value['schema_stored']['child_data']
                elif change == 'transaction':
                    value['after_close']['autocommit'] = 1
                elif change == 'audit':
                    value['operations'][0]['audits'] = {}
                else:
                    index = next(i for i, case in enumerate(values['cases'])
                                 if case['value']['operations'] and case['value']['operations'][0]['logs'])
                    bad['cases'][index] = copy.deepcopy(values['cases'][index])
                    entry = bad['cases'][index]['value']['operations'][0]['logs'][0]
                    if change == 'sql_field':
                        del entry['trace_chain']
                    else:
                        entry['params'] = None
                reject(lambda: module.observation_values(bad, raw, cases, kind))

            typed_index = next(index for index, case in enumerate(values['cases'])
                if '/typed/' in case['id'] and case['value']['operations'][0]['value']['outcome']['ok'])
            for change in ['projection', 'e_sql', 'query_type', 'expressions', 'diagnostic', 'null_state']:
                bad = dict(values, cases=list(values['cases']))
                bad['cases'][typed_index] = copy.deepcopy(values['cases'][typed_index])
                views = bad['cases'][typed_index]['value']['operations'][0]['value']['views']
                if change == 'projection':
                    del views['minimal']
                elif change == 'e_sql':
                    views['full']['e_statements'] = 1
                elif change == 'query_type':
                    views['full']['query_statements'] = True
                elif change == 'expressions':
                    del views['full']['expressions']['ordinary']
                elif change == 'diagnostic':
                    views['minimal']['expressions']['bool_text']['wire'] = None
                else:
                    views['full']['expressions']['integer_text']['ok'] = False
                reject(lambda: module.observation_values(bad, raw, cases, kind))
            for change in ['error', 'audit', 'sql', 'row', 'diagnostic', 'close']:
                bad = dict(oracle, maintainer_probe=dict(oracle['maintainer_probe']))
                observed = bad['maintainer_probe']['observation'] = copy.deepcopy(values)
                if change == 'error':
                    observed['cases'][0]['value']['operations'][0]['value']['error'] = 'fabricated'
                else:
                    value = observed['cases'][typed_index]['value']
                    if change == 'audit':
                        value['operations'][0]['audits'][0]['fields'][0]['value'] = 'fabricated'
                    elif change == 'sql':
                        value['operations'][0]['logs'][0]['sql'] = 'SELECT fabricated'
                    elif change == 'row':
                        value['operations'][0]['after']['item_data'][0]['version'] = 999
                    elif change == 'diagnostic':
                        value['operations'][0]['value']['views']['minimal']['expressions']['bool_text']['human'] = 'fabricated'
                    else:
                        value['after_close']['item_data'].clear()
                reject(lambda: module.cpp_observations(bad, oracle, source))
            failed = values['cases'][typed_index]['value']['operations'][0]['value']['views']['minimal']['expressions']['bool_text']
            for change in ['method', 'root', 'human_suffix']:
                bad = copy.deepcopy(failed)
                if change == 'method':
                    bad['wire']['originalExpression'] = 'E::item(<root>).invented().try_eval()'
                elif change == 'root':
                    bad['wire']['expressionWithBrokenPoint'] = 'E::unrelated(<root>).get_bool_text()<broken>.try_eval()'
                else:
                    bad['human'] += ' changed'
                reject(lambda: module.native_diagnostic(bad, 'item', 'bool_text'))
        previous = module.CORPUS, module.CORPUS_SHA256
        with tempfile.TemporaryDirectory(prefix='teaql_operand_runtime_controls_') as directory:
            path = Path(directory) / 'inputs.json'
            try:
                for change in ['old_expected', 'source_hash', 'profile', 'case', 'order', 'ids', 'seed', 'unicode']:
                    bad = job.strict_json(raw)
                    if change == 'old_expected':
                        bad['historical_expected_results_used'] = True
                    elif change == 'source_hash':
                        bad['source_manifest_sha256'] = '0' * 64
                    elif change == 'profile':
                        bad['source_admitted_profiles'].pop()
                    elif change == 'case':
                        bad['cases'].pop()
                    elif change == 'order':
                        bad['cases'][0], bad['cases'][1] = bad['cases'][1], bad['cases'][0]
                    elif change == 'ids':
                        bad['cases'][0]['input']['ids'] = 'atomic_1000'
                    elif change == 'seed':
                        bad['cases'][0]['input']['seed'] = -1
                    else:
                        bad['unicode_payload'] = 'replacement'
                    path.write_text(json.dumps(bad))
                    module.CORPUS, module.CORPUS_SHA256 = path, job.sha(path.read_bytes())
                    reject(module.fixtures)
            finally:
                module.CORPUS, module.CORPUS_SHA256 = previous
    spec = importlib.util.spec_from_file_location('generated_query_sources_imported_controls', source_guard.__file__)
    imported_guard = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported_guard)
    source_rejections_before = rejected
    for guard in [source_guard, imported_guard]:
        before = job.strict_json(guard.PREDECESSOR.read_bytes())
        after = job.strict_json(guard.CANDIDATE.read_bytes())
        previous = guard.parent.expected_sources()
        job.require(guard.current_sources() == guard.transition(before, after, previous),
                    'Admit the exact current one-owner source transition')
        accepted += 1
        for change in ['predecessor', 'preimage_hash', 'preimage_source', 'terminal', 'schema',
                       'parent', 'semantic_acceptance', 'goal', 'added', 'removed', 'foreign', 'duplicates']:
            bad_before, bad_after = copy.deepcopy(before), copy.deepcopy(after)
            if change == 'predecessor':
                bad_before['production_sha256'] = {}
            elif change in ['preimage_hash', 'preimage_source']:
                name = str(ROOT / next(iter(guard.MODIFIED)))
                key = 'sha256' if change == 'preimage_hash' else 'source'
                bad_before['files'][name][key] = 'changed'
            elif change == 'terminal':
                bad_before['all_raw_children_terminal'] = False
            elif change == 'schema':
                bad_after['schema'] = 'unqualified'
            elif change == 'parent':
                bad_after['parent_candidate_sha256'] = '0' * 64
            elif change == 'semantic_acceptance':
                bad_after['semantic_acceptance'] = True
            elif change == 'goal':
                bad_after['whole_goal_complete'] = True
            elif change == 'added':
                bad_after['production_added'] = ['foreign.cpp']
            elif change == 'removed':
                bad_after['production_sha256'].pop(next(iter(previous)))
            elif change == 'foreign':
                name = next(name for name in previous if name not in guard.MODIFIED)
                bad_after['production_sha256'][name] = '0' * 64
            else:
                bad_after['production_modified'] *= 2
            reject(lambda: guard.transition(bad_before, bad_after, previous))
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        complete_models=6, complete_inputs=656, positive_controls=accepted,
        corruptions_rejected=rejected, source_transition_corruptions_rejected=rejected-source_rejections_before,
        whole_goal_complete=False)))


if __name__ == '__main__':
    main()
