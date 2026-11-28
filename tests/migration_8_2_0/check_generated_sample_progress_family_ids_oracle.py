"""Check the explicit public-SPI experiment without accepting a baseline exception."""
import copy
import importlib.util
import json
import sys

import generated_sample_progress_family_ids_oracle as direct
import run_generated_workflow as workflow
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    spec = importlib.util.spec_from_file_location('family_ids_imported_controls', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    configured = job.strict_json(direct.ORIGINAL.read_bytes())
    default = job.strict_json(direct.base.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/generated_sample_progress_family_ids_8_2_0_original.rs').read_bytes()
    rejected = 0
    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError, ValueError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise RuntimeError('Corrupt public family-ID experiment was accepted')
    for module in [direct, imported]:
        values = module.raw_observations(configured, configured, source)
        native = module.observations(configured, configured, source)
        job.require(len(values['cases']) == len(native['cases']) == 132
            and sum(len(case['value']['records']) for case in values['cases']) == 485,
            'Keep all configured original inputs and actual Info messages')
        for a, b in zip(values['cases'], native['cases']):
            job.require(module.canonical(a['value']['outcome']) == module.canonical(b['value']['outcome']),
                        'Do not normalize business results in the configured reference')
        for key, value in [('complete', False), ('original_sources_after', {}),
            ('model_sha256', '0' * 64), ('configuration', []), ('native_metadata', {}),
            ('maintenance_log_observer', False)]:
            bad = dict(configured)
            bad[key] = value
            reject(lambda: module.observations(bad, configured, source))
        reject(lambda: module.observations(configured, configured, source + b'\n'))
        original_source = default['maintainer_probe']['source']
        for text in [source.decode().replace('=>"School"', '=>"Academy"'),
            source.decode().replace('fn ensure_floor', 'fn different_floor'),
            source.decode().replace('sample fixture write failed', 'hidden failure'),
            original_source, source.decode() + '\n']:
            reject(lambda: module.source_transition(original_source, text))
        for change in ['row', 'report', 'message']:
            bad = dict(configured)
            bad['maintainer_probe'] = dict(configured['maintainer_probe'])
            bad['maintainer_probe']['observation'] = copy.deepcopy(values)
            cases = bad['maintainer_probe']['observation']['cases']
            if change == 'row':
                cases[0]['value']['outcome']['rounds'][0]['after']['school'][0]['name'] = 'different'
            elif change == 'report':
                cases[0]['value']['outcome']['rounds'][0]['report'] = {'error': 'different'}
            else:
                records = next(case['value']['records'] for case in cases if case['value']['records'])
                records[0]['message'] = 'different'
            reject(lambda: module.observations(bad, configured, source))
    saved = sys.argv
    try:
        for timeout in ['0', '-1', '1801']:
            sys.argv = ['workflow', '--generation', __file__, '--generated', __file__,
                '--source', __file__, '--expected', 'unused', '--receipt', __file__,
                '--timeout-seconds', timeout]
            reject(workflow.main)
    finally:
        sys.argv = saved
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        complete_configured_inputs=132, configured_info_messages=485, corruptions_rejected=rejected,
        default_original_retained=True, sdk_modified=False, baseline_exception_accepted=False,
        whole_goal_complete=False)))


if __name__ == '__main__':
    main()
