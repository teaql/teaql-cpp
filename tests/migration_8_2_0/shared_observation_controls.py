"""Validate public observation inputs, seals and corruptions in both Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys

import shared_observation_contract as contract


def main():
    if sys.argv[1:]:
        raise ValueError('This complete control has no selection or skip arguments')
    path = Path(contract.__file__)
    spec = importlib.util.spec_from_file_location('imported_shared_observation_contract', path)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    cases = contract.validate_corpus(contract.strict_json(contract.CORPUS.read_text()))
    expected_path = contract.ROOT / ('measurements/migration/2026_11_23_rust_8_2_0/'
        'shared_observation_original_public_metadata/original_observations.json')
    expected = contract.strict_json(expected_path.read_text())
    corruptions = 0
    altered_candidate_comparisons = 0
    exception_scope_controls = 0
    def reject(call):
        nonlocal corruptions
        try:
            call()
        except (ValueError, TypeError, KeyError):
            corruptions += 1
        else:
            raise ValueError('A corrupted public observation was accepted')
    for module in [contract, imported]:
        module.validate_corpus(module.strict_json(module.CORPUS.read_text()))
        observations = module.validate_expected(expected, cases)
        for changed in [dict(schema='unknown', cases=cases),
                        dict(schema='teaql.cpp.shared_observation_corpus.v1', cases=cases[:-1]),
                        dict(schema='teaql.cpp.shared_observation_corpus.v1', cases=list(reversed(cases)))]:
            reject(lambda: module.validate_corpus(changed))
        for key in ['runtime_commit', 'corpus_sha256', 'fixture_sha256', 'source_sha256', 'observations']:
            changed = copy.deepcopy(expected)
            changed[key] = {} if isinstance(changed[key], dict) else 'unqualified'
            reject(lambda: module.validate_expected(changed, cases))
        name = 'list_00_1_none_end_0_success'
        selected = next(value for value in cases if value['name'] == name)
        original = observations[name]
        for key, replacement in [('restored', False), ('pending', 0), ('values', [True]),
                ('diagnostics_reads', False), ('drops', []), ('active_after', 'Probe.list'),
                ('before', {}), ('terminals', [{'id': 0, 'error': None, 'attributes': {'private': 'canary'}}])]:
            changed = copy.deepcopy(original)
            changed[key] = replacement
            reject(lambda: module.validate_result(changed, selected))
        for changed in ['{"a":1,"a":2}', '{"a":NaN}', '{"a":Infinity}', '{']:
            reject(lambda: module.strict_json(changed))
        for code, output, error in [(1, 'TEAQL_PROBE_RESULT {}\n', ''),
                (0, 'TEAQL_PROBE_RESULT {}\nTEAQL_PROBE_RESULT {}\n', ''),
                (0, 'TEAQL_PROBE_RESULT {}\n', 'PRIVATE-OBSERVATION-ERROR\n')]:
            reject(lambda: module.parse_result(code, output, error))
        for key, replacement in [('values', [2, 1]), ('returned_error', True),
                ('work_polls', ['']), ('work_stops', ['']), ('diagnostics_reads', 0)]:
            changed = copy.deepcopy(original)
            changed[key] = replacement
            module.validate_result(changed, selected)
            if module.same(changed, original):
                raise ValueError('A changed candidate observation compared equal')
            altered_candidate_comparisons += 1
        changed = copy.deepcopy(expected)
        changed['observations'][name]['values'] = [2, 1]
        reject(lambda: module.validate_expected(changed, cases))
        declared = [case for case in cases if module.cleanup_exception_case(case)]
        if len(declared) != 32:
            raise ValueError('Keep the exact approved 32-case exception scope')
        for case in cases:
            original = observations[case['name']]
            candidate = copy.deepcopy(original)
            if module.cleanup_exception_case(case):
                candidate['work_stops'] = ['Probe.list']
                if module.compare_result(case, original, candidate) != module.EXCEPTION:
                    raise ValueError('The approved C++ cleanup contract failed')
                if module.compare_result(case, original, original) is not None:
                    raise ValueError('C++ cleanup inside the original Context is required')
                candidate['panic'] = False
                if module.compare_result(case, original, candidate) is not None:
                    raise ValueError('The cleanup exception hid changed panic propagation')
                exception_scope_controls += 2
            elif module.compare_result(case, original, candidate) != 'exact':
                raise ValueError('An undeclared observation was weakened')
        case = declared[0]
        original = observations[case['name']]
        for key, replacement in [('work_stops', []), ('work_stops', ['Probe.request']),
                ('returned_error', True), ('values', [1]), ('diagnostics_reads', 0),
                ('terminals', [{'id': 0, 'error': 'query_error', 'attributes': {}}])]:
            candidate = copy.deepcopy(original)
            candidate['work_stops'] = ['Probe.list']
            candidate[key] = replacement
            if module.compare_result(case, original, candidate) is not None:
                raise ValueError('A widened lifecycle exception was admitted')
            exception_scope_controls += 1
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'direct_and_imported': True,
        'original_cases': len(cases), 'corruptions_rejected': corruptions,
        'changed_candidate_comparisons_rejected': altered_candidate_comparisons,
        'exception_scope_corruptions_rejected': exception_scope_controls,
        'runtime_executed': False, 'whole_stage_complete': False}))


if __name__ == '__main__':
    main()
