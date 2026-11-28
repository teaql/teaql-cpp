"""Check the bounded current quoted-FK counterpart without weakening comparisons."""
import copy
import importlib.util
import json
from pathlib import Path
import sys

import request_execution_oracle as raw
import request_execution_quoted_fk_oracle as gate
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every direct/imported quoted-FK control')
    spec = importlib.util.spec_from_file_location('imported_request_quoted_fk_gate', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(raw.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/request_execution_8_2_0_original.rs').read_bytes()
    _, cases = raw.inputs()
    native = raw.cpp_observations(original, original, source)
    positives = rejected = 0

    def reject(function):
        nonlocal rejected
        try:
            function()
        except (ValueError, RuntimeError, TypeError, KeyError):
            rejected += 1
        else:
            raise ValueError('An unrelated change passed the quoted-FK counterpart')

    for module in [gate, imported]:
        expected = module.cpp_observations(original, original, source)
        adapted, manifest = module.adapt(native, cases)
        module.compare(adapted, expected)
        job.require(len(manifest['case_ids']) == 913 and len(manifest['recovered_runs']) == 596,
                    'Keep exact explicit exception membership')
        positives += 3
        for field in ['complete', 'model_sha256', 'owned_directory_removed']:
            bad = dict(original)
            bad[field] = False
            reject(lambda: module.cpp_observations(bad, original, source))
        reject(lambda: module.cpp_observations(original, original, source + b'\n'))
        for field in sorted(raw.LOG_FIELDS):
            bad = dict(expected, cases=list(expected['cases']))
            bad['cases'][0] = copy.deepcopy(expected['cases'][0])
            bad['cases'][0]['value']['logs'][0][field] = 'changed'
            reject(lambda: module.compare(bad, expected))
        for field in ['value', 'total_count', 'aggregations', 'error']:
            bad = dict(expected, cases=list(expected['cases']))
            bad['cases'][0] = copy.deepcopy(expected['cases'][0])
            bad['cases'][0]['value']['runs'][0][field] = 'changed'
            reject(lambda: module.compare(bad, expected))
        for field in ['sql', 'debug_sql', 'pretty_sql']:
            bad = dict(native, cases=list(native['cases']))
            index = next(i for i, row in enumerate(native['cases'])
                if any(module.BAD_TOKEN in entry['sql'] for entry in row['value']['logs']))
            bad['cases'][index] = copy.deepcopy(native['cases'][index])
            log = next(entry for entry in bad['cases'][index]['value']['logs']
                if module.BAD_TOKEN in entry['sql'])
            log[field] = log[field].replace(' AS order_id', ' AS unexpected_alias')
            reject(lambda: module.adapt(bad, cases))
        bad = dict(expected, cases=expected['cases'][:-1])
        reject(lambda: module.compare(bad, expected))
        bad = dict(expected, cases=list(reversed(expected['cases'])))
        reject(lambda: module.compare(bad, expected))
        bad = dict(expected, cases=list(expected['cases']))
        bad['cases'][0] = copy.deepcopy(expected['cases'][0])
        bad['cases'][0]['value']['runs'][0]['value'] = 2.0
        reject(lambda: module.compare(bad, expected))
        module.compare(expected, adapted)
        positives += 1
    print(json.dumps(dict(complete=True, optimized=bool(sys.flags.optimize),
        direct_and_imported=True, valid_checks=positives, rejected_corruptions=rejected,
        exact_exception_cases=913, exact_recovered_runs=596)))


if __name__ == '__main__':
    main()
