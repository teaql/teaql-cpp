"""Check complete current variant/governance evidence in both Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import constant_variants_governance_oracle as direct
from run_generator_compiler import ROOT, BASE, load_worker


def main():
    job = load_worker()
    spec = importlib.util.spec_from_file_location('constant_governance_imported_controls', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    source = (ROOT / 'tests/parity/constant_variants_governance_8_2_0_original.rs').read_bytes()
    legacy_source = (ROOT / 'tests/parity/constant_variants_governance_legacy_view_8_2_0_original.rs').read_bytes()
    rejected = 0

    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError, ValueError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise RuntimeError('Corrupt constant variants/governance evidence was accepted')

    for module in [direct, imported]:
        for kind in module.KINDS:
            oracle = job.strict_json((BASE / f'm6_constant_variants_governance_{kind}_original_worker.json').read_bytes())
            module.observations(oracle, oracle, source)
            legacy = job.strict_json((BASE / f'm6_constant_variants_governance_{kind}_legacy_view_original_worker.json').read_bytes())
            module.legacy_observations(legacy, legacy, legacy_source)
        kind = 'numeric'
        raw, cases = module.fixtures(kind)
        oracle = job.strict_json((BASE / f'm6_constant_variants_governance_{kind}_original_worker.json').read_bytes())
        legacy = job.strict_json((BASE / f'm6_constant_variants_governance_{kind}_legacy_view_original_worker.json').read_bytes())
        for bad_source in [source, legacy_source + b'\n', legacy_source.replace(b'.iter().count()', b'.len()')]:
            reject(lambda: module.legacy_source_transition(bad_source))
        for change in ['incomplete', 'different_plan']:
            bad = copy.deepcopy(legacy)
            if change == 'incomplete':
                bad['complete'] = False
            else:
                case = next(case for case in bad['maintainer_probe']['observation']['cases']
                            if case['value'].get('plans'))
                case['value']['plans'][0] = 'different'
            reject(lambda: module.legacy_observations(bad, legacy, legacy_source))
        for change in ['extra_source', 'implementation', 'provenance']:
            bad = copy.deepcopy(legacy)
            if change == 'extra_source':
                bad['cpp_sources']['lib/extra.hpp'] = '0' * 64
            else:
                path = ('lib/RUST_CONFIGURATION.json' if change == 'provenance' else
                        next(path for path in bad['cpp_sources'] if path.endswith('.hpp')))
                bad['cpp_sources'][path] = '0' * 64
            reject(lambda: module.generation_identity(bad, oracle, kind))
        values = oracle['maintainer_probe']['observation']
        governed_index = next(i for i, case in enumerate(cases) if 'governance' in case['input'])
        policy_index = next(i for i, value in enumerate(values['cases']) if value['value'].get('plans'))
        for key, value in [('complete', False), ('outcome', 'compiler_refusal'),
            ('model_sha256', '0' * 64), ('references_after', {}),
            ('original_sources_after', {}), ('owned_directory_removed', False),
            ('publication_directory_removed', False), ('maintenance_sqlite_observer', False)]:
            bad = dict(oracle)
            bad[key] = value
            reject(lambda: module.observations(bad, oracle, source))
        reject(lambda: module.observations(oracle, oracle, source + b'\n'))
        for change in ['missing_case', 'wrong_id', 'wrong_order', 'wrong_kind', 'wrong_input',
            'missing_round', 'missing_after_close', 'missing_ids', 'bad_ids', 'root_type',
            'missing_events', 'missing_plans', 'missing_privacy', 'plan_type']:
            bad = copy.deepcopy(values)
            value = bad['cases'][0]['value']
            governed = bad['cases'][governed_index]['value']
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
                del value['after_close']
            elif change == 'missing_ids':
                del value['rounds'][0]['after']['ids']
            elif change == 'bad_ids':
                value['rounds'][0]['after']['ids'] = [['priority', True]]
            elif change == 'root_type':
                value['rounds'][0]['root'] = True
            elif change == 'missing_events':
                del governed['events']
            elif change == 'missing_plans':
                del governed['plans']
            elif change == 'missing_privacy':
                event = next(event for event in governed['events'] if event['fields'])
                del event['fields'][0]['mask_reason']
            else:
                bad['cases'][policy_index]['value']['plans'][0] = {}
            reject(lambda: module.observation_values(bad, raw, cases, kind))
        for change in ['row', 'error', 'root', 'post_close', 'audit', 'plan']:
            bad = copy.deepcopy(oracle)
            observed = bad['maintainer_probe']['observation']['cases']
            value = observed[0]['value']
            if change == 'row':
                value['rounds'][0]['after']['priority_data'][0]['rank'] = 999
            elif change == 'error':
                value['rounds'][0]['error'] = 'different'
            elif change == 'root':
                value['rounds'][0]['root'] = 999
            elif change == 'post_close':
                value['after_close']['priority_data'].clear()
            elif change == 'audit':
                observed[governed_index]['value']['events'][0]['entity'] = 'different'
            else:
                observed[policy_index]['value']['plans'][0] = 'different'
            reject(lambda: module.observations(bad, oracle, source))
        previous = module.CORPUS, module.CORPUS_SHA256
        with tempfile.TemporaryDirectory(prefix='teaql_constant_governance_controls_') as directory:
            path = Path(directory) / 'inputs.json'
            try:
                for change in ['old_expectations', 'missing_model', 'source_hash', 'model_hash',
                    'old_hash', 'group_count', 'missing_case', 'wrong_state', 'wrong_policy', 'audit_failure']:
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
                        bad['groups'][0]['historical_input_sha256'] = '0' * 64
                    elif change == 'group_count':
                        bad['groups'][1]['count'] = 959
                    elif change == 'missing_case':
                        bad['cases'].pop()
                    elif change == 'wrong_state':
                        bad['cases'][0]['input']['state'] = 'different'
                    else:
                        case = next(case for case in bad['cases'] if case['family'] == 'governance')
                        case['input']['governance' if change == 'wrong_policy' else 'audit_fail'] = 'different'
                    path.write_text(json.dumps(bad))
                    module.CORPUS, module.CORPUS_SHA256 = path, job.sha(path.read_bytes())
                    reject(lambda: module.fixtures(kind))
            finally:
                module.CORPUS, module.CORPUS_SHA256 = previous
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        complete_current_runtime_models=2, complete_runtime_inputs=996, constant_variant_inputs=36,
        governance_inputs=960, corruptions_rejected=rejected, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
