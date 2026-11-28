"""Exercise complete execution admission and corruption controls in both modes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys

import request_execution_oracle as gate
from run_generator_compiler import ROOT, load_worker


def altered_result(original, transform):
    result = dict(original)
    result['maintainer_probe'] = dict(original['maintainer_probe'])
    result['maintainer_probe']['observation'] = transform(original['maintainer_probe']['observation'])
    return result


def changed_case(result, transform):
    replacement = dict(result, cases=list(result['cases']))
    replacement['cases'][0] = copy.deepcopy(result['cases'][0])
    transform(replacement['cases'][0]['value'])
    return replacement


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every ordinary/optimized execution control')
    spec = importlib.util.spec_from_file_location('imported_request_execution_gate', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(gate.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/request_execution_8_2_0_original.rs').read_bytes()
    positives = rejected = 0

    def reject(function):
        nonlocal rejected
        try:
            function()
        except (ValueError, RuntimeError, TypeError):
            rejected += 1
        else:
            raise ValueError('Corrupted execution evidence was accepted')

    for module in [gate, imported]:
        before = module.canonical(original)
        module.inputs()
        module.observations(original, original, source)
        expected = module.cpp_observations(original, original, source)
        module.compare(expected, copy.deepcopy(expected))
        positives += 4
        for key, value in [('complete', 1), ('owned_directory_removed', False),
                           ('model_sha256', '0' * 64), ('outcome', 'running')]:
            bad = dict(original)
            bad[key] = value
            reject(lambda: module.observations(bad, original, source))
        for key, value in [('source_sha256', '0' * 64), ('artifacts', {}), ('source', 'changed')]:
            bad = dict(original, maintainer_probe=dict(original['maintainer_probe']))
            bad['maintainer_probe'][key] = value
            reject(lambda: module.observations(bad, original, source))
        transforms = [
            lambda result: dict(result, input=result['input'] + '\n'),
            lambda result: dict(result, cases=result['cases'][:-1]),
            lambda result: dict(result, cases=list(reversed(result['cases']))),
            lambda result: changed_case(result, lambda value: value['runs'][0].update(value=True)),
            lambda result: changed_case(result, lambda value: value['logs'].clear()),
        ]
        for transform in transforms:
            bad = altered_result(original, transform)
            reject(lambda: module.observations(bad, original, source))
        for field in ['value', 'total_count', 'aggregations', 'error']:
            bad = changed_case(expected, lambda value: value['runs'][0].update({field: 'changed'}))
            reject(lambda: module.compare(bad, expected))
        for field in sorted(module.LOG_FIELDS):
            bad = changed_case(expected, lambda value: value['logs'][0].update({field: 'changed'}))
            reject(lambda: module.compare(bad, expected))
        for transform in transforms[:3]:
            reject(lambda: module.compare(transform(expected), expected))
        bad = changed_case(expected, lambda value: value['runs'][0].update(value=2.0))
        reject(lambda: module.compare(bad, expected))
        bad = changed_case(expected, lambda value: value.update(extra=True))
        reject(lambda: module.compare(bad, expected))
        module.compare(expected, copy.deepcopy(expected))
        positives += 1
        job.require(module.canonical(original) == before, 'Keep the raw original immutable')
    print(json.dumps(dict(complete=True, optimized=bool(sys.flags.optimize),
        valid_checks=positives, rejected_corruptions=rejected, direct_and_imported=True)))


if __name__ == '__main__':
    main()
