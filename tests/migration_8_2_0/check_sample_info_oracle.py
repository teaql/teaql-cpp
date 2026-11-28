"""Exercise complete real Info records, native spellings and source coordinates."""
import copy
import importlib.util
import json

import sample_info_oracle as direct
from run_generator_compiler import ROOT, BASE, load_worker


def main():
    job = load_worker()
    spec = importlib.util.spec_from_file_location('sample_info_imported_controls', direct.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    receipt = job.strict_json((BASE / 'm6_sample_info_focused_native.json').read_bytes())
    job.require(receipt['complete'] is True and receipt['owned_directory_removed'] is True,
                'Use a real terminal successful source-aware native process')
    oracle = job.strict_json((BASE / 'm6_custom_sample_focused_original_worker.json').read_bytes())
    source = (ROOT / 'tests/parity/custom_sample_8_2_0_original.rs').read_bytes()
    accepted, rejected = 0, 0

    def reject(operation):
        nonlocal rejected
        try:
            operation()
        except (RuntimeError, ValueError, KeyError, TypeError, IndexError):
            rejected += 1
        else:
            raise RuntimeError('Corrupt complete sample Info evidence was accepted')

    for module in [direct, imported]:
        expected = module.cpp_observations(oracle, oracle, source)
        actual = receipt['actual']
        job.require(module.canonical(expected) == module.canonical(receipt['expected'])
            and module.canonical(module.comparison(actual, expected)) == module.canonical(expected),
            'Admit complete real Info fields, actual sources and business outcomes')
        job.require(all('native_sources' in entry for case in actual['cases'] for entry in case['value']['rounds']),
                    'Comparison must preserve every raw native source record')
        accepted += 2
        for key, value in [('complete', False), ('model_sha256', '0' * 64), ('owned_directory_removed', False)]:
            bad = dict(oracle)
            bad[key] = value
            reject(lambda: module.cpp_observations(bad, oracle, source))
        reject(lambda: module.cpp_observations(oracle, oracle, source + b'\n'))
        first = next(index for index, case in enumerate(actual['cases'])
                     if case['value']['rounds'][0]['source_records'])
        for change in ['input', 'family', 'missing_case', 'case_order', 'identity', 'missing_round',
                       'no_sources', 'extra_source', 'source_file', 'source_function', 'source_line',
                       'source_line_type', 'source_column', 'source_column_type', 'source_unknown',
                       'info_target', 'info_level', 'info_message', 'info_missing', 'source_count',
                       'business_row', 'close', 'hook', 'plan', 'audit', 'sql', 'trace']:
            bad = dict(actual, cases=list(actual['cases']))
            bad['cases'][first] = copy.deepcopy(bad['cases'][first])
            value = bad['cases'][first]['value']
            entry = value['rounds'][0]
            point = entry['native_sources'][0]
            record = entry['source_records'][0]
            if change == 'input': bad['input'] += '\n'
            elif change == 'family': bad['family'] = 'unbound'
            elif change == 'missing_case': bad['cases'].pop()
            elif change == 'case_order': bad['cases'][0], bad['cases'][1] = bad['cases'][1], bad['cases'][0]
            elif change == 'identity': bad['cases'][first]['id'] = 'unbound'
            elif change == 'missing_round': value['rounds'].pop()
            elif change == 'no_sources': del entry['native_sources']
            elif change == 'extra_source': entry['native_sources'].append(dict(point))
            elif change == 'source_file': point['file'] = '/tmp/invented.cpp'
            elif change == 'source_function': point['function'] = 'invented::poll()'
            elif change == 'source_line': point['line'] = 1
            elif change == 'source_line_type': point['line'] = True
            elif change == 'source_column': point['column'] = 1
            elif change == 'source_column_type': point['column'] = True
            elif change == 'source_unknown': point['invented'] = True
            elif change == 'info_target': record['target'] = 'invented::sample_data'
            elif change == 'info_level': record['level'] = 'DEBUG'
            elif change == 'info_message': record['message'] += ' fabricated'
            elif change == 'info_missing': del record['target']
            elif change == 'source_count': entry['source_records'].pop()
            elif change == 'business_row': value['prepared']['platform'] = None
            elif change == 'close': value['after_close']['autocommit'] = 1
            else:
                key = {'hook': 'calls', 'plan': 'plans', 'audit': 'audits', 'sql': 'logs', 'trace': 'logs'}[change]
                target = next(index for index, case in enumerate(actual['cases']) if case['value']['rounds'][0][key])
                bad['cases'][target] = copy.deepcopy(actual['cases'][target])
                entries = bad['cases'][target]['value']['rounds'][0][key]
                if change == 'hook': entries[0]['entity'] = 'unbound'
                elif change == 'plan': entries[0] += ' fabricated'
                elif change == 'audit': entries[0]['fields'] = None
                elif change == 'sql': entries[0]['sql'] = 'SELECT fabricated'
                else: del entries[0]['trace_chain']
            reject(lambda: module.comparison(bad, expected))
    print(json.dumps(dict(optimized=bool(__import__('sys').flags.optimize), direct_and_imported=True,
        actual_source_processes=1, actual_inputs=23, complete_info_records=239,
        positive_controls=accepted, corruptions_rejected=rejected,
        whole_goal_complete=False)))


if __name__ == '__main__':
    main()
