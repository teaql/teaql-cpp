"""Exercise complete page admission and comparison in both Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import page_convenience_oracle as gate
from run_generator_compiler import ROOT, load_worker


def changed_case(result, transform):
    replacement = dict(result, cases=list(result['cases']))
    replacement['cases'][0] = copy.deepcopy(result['cases'][0])
    transform(replacement['cases'][0]['value'])
    return replacement


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every direct/imported page control')
    spec = importlib.util.spec_from_file_location('imported_page_convenience_gate', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(gate.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/page_convenience_8_2_0_original.rs').read_bytes()
    positives = rejected = 0

    def reject(function):
        nonlocal rejected
        try:
            function()
        except (ValueError, RuntimeError, TypeError, KeyError):
            rejected += 1
        else:
            raise ValueError('Corrupted page evidence was accepted')

    for module in [gate, imported]:
        before = module.canonical(original)
        _, cases = module.inputs()
        values = module.observations(original, original, source)
        expected = module.cpp_observations(original, original, source)
        adapted, manifest = module.adapt(values, cases)
        module.compare(adapted, expected)
        positives += 4
        job.require(len(manifest['case_ids']) == 254 and len(manifest['recovered_runs']) == 284,
                    'Preserve exact exception membership')
        for key, value in [('complete', 1), ('owned_directory_removed', False),
                           ('model_sha256', '0' * 64), ('outcome', 'running')]:
            bad = dict(original)
            bad[key] = value
            reject(lambda: module.observations(bad, original, source))
        for key, value in [('source_sha256', '0' * 64), ('artifacts', {}), ('source', 'changed')]:
            bad = dict(original, maintainer_probe=dict(original['maintainer_probe']))
            bad['maintainer_probe'][key] = value
            reject(lambda: module.observations(bad, original, source))
        reject(lambda: module.observations(original, original, source + b'\n'))
        for field in sorted(module.RUN_FIELDS):
            bad = changed_case(expected, lambda value: value['runs'][0].update({field: 'changed'}))
            reject(lambda: module.compare(bad, expected))
        for field in sorted(module.request.LOG_FIELDS):
            bad = changed_case(expected, lambda value: value['logs'][0].update({field: 'changed'}))
            reject(lambda: module.compare(bad, expected))
        for invalid in [2.0, True]:
            def numeric(value):
                value['runs'][0]['value'][0][0] = invalid
            reject(lambda: module.compare(changed_case(expected, numeric), expected))
        reject(lambda: module.compare(dict(expected, cases=expected['cases'][:-1]), expected))
        reject(lambda: module.compare(dict(expected, cases=list(reversed(expected['cases']))), expected))
        reject(lambda: module.compare(dict(expected, input=expected['input'] + '\n'), expected))
        for field in ['sql', 'debug_sql', 'pretty_sql']:
            bad = dict(values, cases=list(values['cases']))
            index = next(i for i, row in enumerate(values['cases'])
                if any(module.BAD_TOKEN in log['sql'] for log in row['value']['logs']))
            bad['cases'][index] = copy.deepcopy(values['cases'][index])
            log = next(log for log in bad['cases'][index]['value']['logs']
                if module.BAD_TOKEN in log['sql'])
            log[field] = log[field].replace(' AS order_id', ' AS invalid_alias')
            reject(lambda: module.adapt(bad, cases))
        with tempfile.TemporaryDirectory(prefix='teaql_page_corpus_controls_') as directory:
            old = module.CORPUS
            module.CORPUS = Path(directory) / 'cases.json'
            try:
                module.CORPUS.write_bytes(old.read_bytes())
                module.inputs()
                positives += 1
                module.CORPUS.write_bytes(old.read_bytes() + b'\n')
                reject(module.inputs)
            finally:
                module.CORPUS = old
        job.require(not Path(directory).exists(), 'Remove owned corpus controls')
        job.require(module.canonical(original) == before, 'Keep raw original observations immutable')
    print(json.dumps(dict(complete=True, optimized=bool(sys.flags.optimize),
        direct_and_imported=True, valid_checks=positives, rejected_corruptions=rejected)))


if __name__ == '__main__':
    main()
