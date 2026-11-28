"""Qualify complete custom sample input ancestry under ordinary/optimized Python."""
import copy
import gzip
import importlib.util
import json
from pathlib import Path
import shutil
import tempfile

import custom_sample_oracle as direct
from run_generator_compiler import ROOT, BASE, load_worker


def runtime_controls(module, reject, job):
    accepted = 0
    source = (ROOT / 'tests/parity/custom_sample_8_2_0_original.rs').read_bytes()
    raw, cases = module.fixtures()
    for family in ['full', 'focused']:
        oracle = job.strict_json((BASE / f'm6_custom_sample_{family}_original_worker.json').read_bytes())
        values = module.observations(oracle, oracle, source)
        native = module.cpp_observations(oracle, oracle, source)
        expected = copy.deepcopy(values)
        for case in expected['cases']:
            for entry in case['value']['rounds']:
                del entry['source_records']
        job.require(module.canonical(expected) == module.canonical(native)
            and all('source_records' in entry for case in values['cases'] for entry in case['value']['rounds']),
            'The native Info facade removes only original facade metadata and preserves the original')
        accepted += 2
        for key, value in [('complete', False), ('outcome', 'compiler_refusal'),
                           ('owned_directory_removed', False), ('publication_directory_removed', False),
                           ('model_sha256', '0' * 64), ('references_after', {}),
                           ('original_sources_after', {}), ('native_metadata', {}), ('configuration', {})]:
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
        for change in ['input', 'family', 'missing', 'order', 'identity', 'schema', 'schema_row',
                       'prepared', 'round', 'before', 'after', 'report', 'close', 'close_type']:
            bad = dict(values, cases=list(values['cases']))
            bad['cases'][0] = copy.deepcopy(bad['cases'][0])
            value = bad['cases'][0]['value']
            if change == 'input': bad['input'] += '\n'
            elif change == 'family': bad['family'] = 'unqualified'
            elif change == 'missing': bad['cases'].pop()
            elif change == 'order': bad['cases'][0], bad['cases'][1] = bad['cases'][1], bad['cases'][0]
            elif change == 'identity': bad['cases'][0]['id'] = 'unbound'
            elif change == 'schema': value['schema_error'] = 'fabricated'
            elif change == 'schema_row': value['schema_stored']['platform'] = []
            elif change == 'prepared': value['prepared']['order_status'] = None
            elif change == 'round': value['rounds'].pop()
            elif change == 'before': value['rounds'][0]['before']['autocommit'] = False
            elif change == 'after': value['rounds'][0]['after']['record'] = None
            elif change == 'report': value['rounds'][0]['report']['error'] = 'fabricated'
            elif change == 'close': value['after_close']['ids'] = None
            else: value['after_close']['autocommit'] = 1
            reject(lambda: module.observation_values(bad, raw, cases))
        for change in ['hook', 'hook_entity', 'plan', 'sql', 'sql_binding', 'sql_trace', 'sql_type',
                       'audit', 'audit_field', 'audit_trace', 'message', 'info_level', 'info_target', 'info_message']:
            key = ('calls' if change.startswith('hook') else 'plans' if change == 'plan'
                else 'logs' if change.startswith('sql') else 'audits' if change.startswith('audit')
                else 'messages' if change == 'message' else 'source_records')
            index = next(index for index, case in enumerate(values['cases'])
                         if case['value']['rounds'][0][key])
            bad = dict(values, cases=list(values['cases']))
            bad['cases'][index] = copy.deepcopy(bad['cases'][index])
            entries = bad['cases'][index]['value']['rounds'][0][key]
            if change == 'hook': entries[0]['hook'] = 'invented'
            elif change == 'hook_entity': entries[0]['entity'] = 'unbound'
            elif change in ['plan', 'message']: entries[0] += ' fabricated'
            elif change == 'sql': entries[0]['sql'] = 'SELECT fabricated'
            elif change == 'sql_binding': entries[0]['params'] = None
            elif change == 'sql_trace': del entries[0]['trace_chain']
            elif change == 'sql_type': entries[0]['result_count'] = True
            elif change == 'audit': entries[0]['entity'] = 'unbound'
            elif change == 'audit_field': entries[0]['fields'] = None
            elif change == 'audit_trace': entries[0]['trace'] = None
            elif change == 'info_level': entries[0]['level'] = 'DEBUG'
            elif change == 'info_target': entries[0]['target'] = 'invented::sample_data'
            else: entries[0]['message'] += ' fabricated'
            reject(lambda: module.observation_values(bad, raw, cases))
    old_index = module.INDEX
    with tempfile.TemporaryDirectory(prefix='teaql_custom_index_controls_') as directory:
        module.INDEX = Path(directory) / 'index.json'
        try:
            original = old_index.read_bytes()
            module.INDEX.write_bytes(original)
            job.require(set(module.original_index()) == {'full', 'focused'}, 'Admit the exact compact original index')
            accepted += 1
            module.INDEX.write_bytes(original + b'\n')
            reject(module.original_index)
            target = Path(directory) / 'real.json'
            target.write_bytes(original)
            module.INDEX.unlink()
            module.INDEX.symlink_to(target)
            reject(module.original_index)
        finally:
            module.INDEX = old_index
    return accepted


def main():
    job = load_worker()
    spec = importlib.util.spec_from_file_location('custom_sample_imported_controls', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    accepted, rejected = 0, 0

    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError, ValueError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise RuntimeError('Corrupt complete custom sample input evidence was accepted')

    for module in [direct, imported]:
        raw, cases = module.fixtures()
        job.require(len(cases) == 163 and sum(case['input']['rounds'] for case in cases) == 208,
                    'Admit all current full/focused inputs')
        accepted += 1
        valid = job.strict_json(raw)
        job.require(len(module.corpus_values(dict(reversed(list(valid.items()))))) == 163,
                    'Semantic dictionary key ordering does not change the fixed input')
        accepted += 1
        for change in ['schema', 'historical_expected', 'source_model', 'source_hash', 'model',
                       'model_hash', 'archive_hash', 'archive_path', 'count', 'calls', 'indices',
                       'missing', 'extra', 'order', 'identity', 'family', 'ancestry', 'seed',
                       'rounds', 'checker', 'behavior', 'policy', 'logging', 'fault', 'unknown']:
            bad = copy.deepcopy(valid)
            if change == 'schema': bad['schema'] = 'historical'
            elif change == 'historical_expected': bad['historical_expected_results_used'] = True
            elif change == 'source_model': bad['source_model'] = '/tmp/unbound.xml'
            elif change == 'source_hash': bad['source_model_sha256'] = '0' * 64
            elif change == 'model': bad['model'] = '/tmp/unbound.xml'
            elif change == 'model_hash': bad['model_sha256'] = '0' * 64
            elif change == 'archive_hash': bad['groups'][0]['historical_input_sha256'] = '0' * 64
            elif change == 'archive_path': bad['groups'][0]['historical_input_artifact'] = '/tmp/unbound.gz'
            elif change == 'count': bad['groups'][0]['inputs'] = 139
            elif change == 'calls': bad['groups'][1]['calls'] = True
            elif change == 'indices': bad['groups'][1]['indices'][0] = 0
            elif change == 'missing': bad['cases'].pop()
            elif change == 'extra': bad['cases'].append(bad['cases'][0])
            elif change == 'order': bad['cases'][0], bad['cases'][1] = bad['cases'][1], bad['cases'][0]
            elif change == 'identity': bad['cases'][0]['id'] = 'unbound'
            elif change == 'family': bad['cases'][0]['family'] = 'focused'
            elif change == 'ancestry': bad['cases'][140]['historical_index'] = 0
            elif change == 'unknown': bad['unqualified'] = True
            else:
                key = {'policy': 'governance', 'logging': 'enabled'}.get(change, change)
                bad['cases'][0]['input'][key] = {'seed': 8, 'rounds': True, 'enabled': False}.get(key, 'unqualified')
            reject(lambda: module.corpus_values(bad))
        old_root, old_corpus = module.ROOT, module.CORPUS
        with tempfile.TemporaryDirectory(prefix='teaql_custom_input_controls_') as directory:
            root = Path(directory)
            paths = [module.SOURCE_MODEL, module.MODEL, *[group['historical_input_artifact'] for group in valid['groups']]]
            for name in paths:
                target = root / name
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(old_root / name, target)
            module.ROOT = root
            module.CORPUS = root / 'inputs.json'
            try:
                module.CORPUS.write_bytes(raw)
                job.require(len(module.fixtures()[1]) == 163, 'Admit exact isolated copied input evidence')
                accepted += 1
                module.CORPUS.write_bytes(raw + b'\n')
                reject(module.fixtures)
                for name in paths[:2]:
                    target = root / name
                    source = target.read_bytes()
                    target.write_bytes(source + b'\n')
                    reject(lambda: module.corpus_values(valid))
                    target.write_bytes(source)
                    link_target = root / (target.name + '.real')
                    target.rename(link_target)
                    target.symlink_to(link_target)
                    reject(lambda: module.corpus_values(valid))
                    target.unlink()
                    link_target.rename(target)
                for name in paths[2:]:
                    target = root / name
                    source = target.read_bytes()
                    parsed = job.strict_json(gzip.decompress(source))
                    parsed['cases'][0]['input']['seed'] = 8
                    target.write_bytes(gzip.compress(json.dumps(parsed).encode(), mtime=0))
                    reject(lambda: module.corpus_values(valid))
                    target.write_bytes(source)
                module.CORPUS.write_bytes(raw)
                link_target = root / 'inputs.real'
                module.CORPUS.rename(link_target)
                module.CORPUS.symlink_to(link_target)
                reject(module.fixtures)
            finally:
                module.ROOT, module.CORPUS = old_root, old_corpus
        accepted += runtime_controls(module, reject, job)
    print(json.dumps(dict(optimized=bool(__import__('sys').flags.optimize), direct_and_imported=True,
        inputs=163, calls=208, positive_controls=accepted, corruptions_rejected=rejected,
        complete_original_processes=2, original_runtime_evidence=True,
        cpp_runtime_acceptance=False, whole_goal_complete=False)))


if __name__ == '__main__':
    main()
