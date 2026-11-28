"""Qualify complete sample evidence and corruption rejection in both Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import sample_workflows_oracle as direct
from run_generator_compiler import ROOT, BASE, load_worker


def main():
    job = load_worker()
    spec = importlib.util.spec_from_file_location('sample_workflows_imported_controls', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    rejected = 0
    accepted = 0

    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError, ValueError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise RuntimeError('Corrupt current sample workflow evidence was accepted')

    originals = {kind: job.strict_json((BASE / f'm6_sample_workflows_{kind}_original_worker.json').read_bytes())
                 for kind in ['relations', 'state']}
    sources = {kind: (ROOT / f'tests/parity/sample_workflows_{kind}_8_2_0_original.rs').read_bytes()
               for kind in originals}
    for module in [direct, imported]:
        raw, cases = module.fixtures()
        for kind, oracle in originals.items():
            source = sources[kind]
            values = module.raw_observations(oracle, oracle, source)
            job.require(len(values['cases']) == (144 if kind == 'state' else 47),
                        'The positive control must admit the complete model')
            accepted += 1
            for key, value in [('complete', False), ('outcome', 'compiler_refusal'),
                ('model_sha256', '0' * 64), ('references_after', {}),
                ('original_sources_after', {}), ('owned_directory_removed', False),
                ('publication_directory_removed', False), ('maintenance_sqlite_observer', False),
                ('worker_sha256', '0' * 64), ('native_artifacts', {})]:
                bad = dict(oracle)
                bad[key] = value
                reject(lambda: module.raw_observations(bad, oracle, source))
            reject(lambda: module.raw_observations(oracle, oracle, source + b'\n'))
            for change in ['source_hash', 'artifact', 'observation', 'compiler_exit']:
                bad = dict(oracle)
                if change == 'compiler_exit':
                    bad['steps'] = copy.deepcopy(oracle['steps'])
                    next(step for step in bad['steps']
                         if step['label'] == 'maintainer_probe_compile')['exit_code'] = 1
                else:
                    bad['maintainer_probe'] = dict(oracle['maintainer_probe'])
                    if change == 'source_hash':
                        bad['maintainer_probe']['source_sha256'] = '0' * 64
                    elif change == 'artifact':
                        bad['maintainer_probe']['artifacts'] = {}
                    else:
                        bad['maintainer_probe']['observation'] = dict(values, cases=values['cases'][:-1])
                reject(lambda: module.raw_observations(bad, oracle, source))
            for label in ['observer_compile', 'configuration_observer_compile', 'scalar_observer_compile',
                          'native_metadata_observer_compile', 'maintainer_probe_compile']:
                bad = dict(oracle)
                bad['steps'] = copy.deepcopy(oracle['steps'])
                command = next(step for step in bad['steps'] if step['label'] == label)['command']
                command[command.index('--extern') + 1] = 'unrelated=/tmp/unbound.rlib'
                reject(lambda: module.compiler_inputs(bad))
            for change in ['missing', 'order', 'identity', 'input', 'scope']:
                bad = dict(values, cases=list(values['cases']))
                if change == 'missing':
                    bad['cases'].pop()
                elif change == 'order':
                    bad['cases'][0], bad['cases'][1] = bad['cases'][1], bad['cases'][0]
                elif change == 'identity':
                    bad['cases'][0] = dict(bad['cases'][0], id='different')
                elif change == 'input':
                    bad['input'] = '{}'
                else:
                    bad['scope'] = 'unqualified'
                reject(lambda: module.observation_values(bad, raw, cases, kind))

        relations = originals['relations']
        relation_values = relations['maintainer_probe']['observation']
        for scope, count in [('execution', 46), ('automatic_schema', 1), ('state', 144)]:
            kind = 'state' if scope == 'state' else 'relations'
            selected = module.observations(originals[kind], originals[kind], sources[kind], scope)
            job.require(len(selected['cases']) == count and selected['scope'] == scope,
                        'The positive control must admit the complete disjoint partition')
            accepted += 1
        for kind, scope in [('state', 'execution'), ('state', 'automatic_schema'),
                            ('relations', 'state'), ('relations', 'unknown')]:
            reject(lambda: module.observations(originals[kind], originals[kind], sources[kind], scope))

        auto_index = next(index for index, case in enumerate(relation_values['cases'])
                          if case['id'] == 'automatic_schema/000')
        for change in ['round', 'close', 'root_table', 'transaction', 'column', 'historical_row',
                       'report', 'schema_close', 'schema_error', 'schema_identity']:
            bad = dict(relation_values, cases=list(relation_values['cases']))
            index = auto_index if change.startswith('schema_') else 0
            bad['cases'][index] = copy.deepcopy(bad['cases'][index])
            value = bad['cases'][index]['value']
            if change == 'round':
                value['rounds'].pop()
            elif change == 'close':
                del value['after_close']
            elif change == 'root_table':
                del value['rounds'][0]['before']['platform_data']
            elif change == 'transaction':
                value['rounds'][0]['after']['autocommit'] = 1
            elif change == 'column':
                del value['rounds'][0]['after']['device_data'][0]['version']
            elif change == 'historical_row':
                value['rounds'][0]['tables']['device_data'][0].pop()
            elif change == 'report':
                del value['rounds'][0]['report']['skipped']
            elif change == 'schema_close':
                del value['after_close']
            elif change == 'schema_error':
                value['error'] = False
            else:
                value['root'] = 'unqualified'
            reject(lambda: module.observation_values(bad, raw, cases, 'relations'))

        state = originals['state']
        state_values = state['maintainer_probe']['observation']
        for change in ['default', 'seed_bool', 'scale', 'references', 'reference_bool', 'picks',
                       'pick_bool', 'unused_negative', 'generated', 'skipped', 'reason', 'converted',
                       'conversion_bool', 'conversion_overflow']:
            bad = dict(state_values, cases=list(state_values['cases']))
            bad['cases'][0] = copy.deepcopy(bad['cases'][0])
            value = bad['cases'][0]['value']
            if change == 'default':
                bad['default_plan'] = dict(scale='Tiny', seed=0)
            elif change == 'seed_bool':
                value['seed'] = False
            elif change == 'scale':
                value['scale'] = 'Medium'
            elif change == 'references':
                value['references'] = []
            elif change == 'reference_bool':
                next(iter(value['references'].values())).append(False)
            elif change == 'picks':
                value['picks'].pop()
            elif change == 'pick_bool':
                value['picks'][0]['pick'] = False
            elif change == 'unused_negative':
                value['picks'][0]['unused'] = -1
            elif change == 'generated':
                next_key = next(iter(value['generated']))
                value['generated'][next_key] = 0
            elif change == 'skipped':
                value['skipped'].pop()
            elif change == 'reason':
                del value['skipped'][0]['reason']
            elif change == 'converted':
                value['converted'].pop()
            elif change == 'conversion_bool':
                value['converted'][0] = False
            else:
                value['converted'][0] = 2**64
            reject(lambda: module.observation_values(bad, raw, cases, 'state'))

        for kind, change in [('relations', 'row'), ('relations', 'schema_error'), ('relations', 'close'),
                             ('state', 'choice'), ('state', 'duplicate'), ('state', 'conversion')]:
            oracle = originals[kind]
            bad = dict(oracle, maintainer_probe=dict(oracle['maintainer_probe']))
            values = bad['maintainer_probe']['observation'] = copy.deepcopy(oracle['maintainer_probe']['observation'])
            if kind == 'relations':
                if change == 'row':
                    values['cases'][0]['value']['rounds'][0]['after']['device_data'][0]['name'] = 'different'
                elif change == 'schema_error':
                    values['cases'][auto_index]['value']['error'] = None
                else:
                    values['cases'][0]['value']['after_close']['device_data'].clear()
            else:
                value = values['cases'][0]['value']
                if change == 'choice':
                    value['picks'][0]['pick'] = 1
                elif change == 'duplicate':
                    next(iter(value['references'].values())).append(77)
                else:
                    value['converted'][0] = 1
            reject(lambda: module.raw_observations(bad, oracle, sources[kind]))

        previous = module.CORPUS, module.CORPUS_SHA256
        with tempfile.TemporaryDirectory(prefix='teaql_sample_workflows_controls_') as directory:
            path = Path(directory) / 'inputs.json'
            try:
                for change in ['old_expectations', 'model', 'source_hash', 'model_hash', 'old_hash',
                               'helper_hash', 'case', 'call', 'choice', 'schema', 'reorder']:
                    bad = job.strict_json(raw)
                    if change == 'old_expectations':
                        bad['historical_expected_results_used'] = True
                    elif change == 'model':
                        bad['models'].pop()
                    elif change == 'source_hash':
                        bad['models'][0]['source_model_sha256'] = '0' * 64
                    elif change == 'model_hash':
                        bad['models'][0]['model_sha256'] = '0' * 64
                    elif change == 'old_hash':
                        bad['groups'][0]['historical_input_sha256'] = '0' * 64
                    elif change == 'helper_hash':
                        bad['value_fixture_source_sha256'] = '0' * 64
                    elif change == 'case':
                        bad['cases'].pop(0)
                    elif change == 'call':
                        bad['cases'][0]['input']['rounds'] += 1
                    elif change == 'choice':
                        next(case for case in bad['cases'] if case['kind'] == 'state')['input']['picks'].pop()
                    elif change == 'schema':
                        bad['cases'].pop()
                    else:
                        bad['cases'][0], bad['cases'][1] = bad['cases'][1], bad['cases'][0]
                    path.write_text(json.dumps(bad))
                    module.CORPUS, module.CORPUS_SHA256 = path, job.sha(path.read_bytes())
                    reject(module.fixtures)
            finally:
                module.CORPUS, module.CORPUS_SHA256 = previous
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), direct_and_imported=True,
        declared_models=2, complete_inputs=191, historical_inputs=190, execution_calls=68,
        reference_choices=2304, positive_controls=accepted, corruptions_rejected=rejected,
        whole_goal_complete=False)))


if __name__ == '__main__':
    main()
