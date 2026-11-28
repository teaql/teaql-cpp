"""Exercise trusted metadata admission and clock controls in both Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import query_metadata_observer_oracle as gate
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every direct/imported observer control')
    spec = importlib.util.spec_from_file_location('imported_metadata_gate', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(gate.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/query_metadata_observer_8_2_0_original.rs').read_bytes()
    positives = rejected = 0

    def reject(function):
        nonlocal rejected
        try:
            function()
        except (ValueError, RuntimeError, TypeError, KeyError):
            rejected += 1
        else:
            raise ValueError('Corrupted query metadata evidence was accepted')

    for module in [gate, imported]:
        before = module.canonical(original)
        values = module.observations(original, original, source)
        expected = module.cpp_observations(original, original, source)
        module.compare(expected, expected)
        job.require(module.canonical(module.adapt(values)) == module.canonical(expected),
                    'Admit only the declared native count method spelling')
        positives += 4
        event_index = next(i for i, row in enumerate(expected['cases'])
            if row['value']['events'] and row['value']['events'][0]['started_nanos'] > 0)

        def changed(transform, index=event_index):
            result = dict(expected, cases=list(expected['cases']))
            result['cases'][index] = copy.deepcopy(expected['cases'][index])
            transform(result['cases'][index]['value'])
            return result

        def shifted(value):
            event = value['events'][0]
            event['started_nanos'] += 1
            event['ended_nanos'] += 1
            start_sec, start_ns = divmod(event['started_nanos'], 10**9)
            end_sec, end_ns = divmod(event['ended_nanos'], 10**9)
            event['metadata'] = module.CLOCK_PAIR.sub(
                f'started_at: SystemTime {{ tv_sec: {start_sec}, tv_nsec: {start_ns} }}, '
                f'ended_at: SystemTime {{ tv_sec: {end_sec}, tv_nsec: {end_ns} }}',
                event['metadata'])
        module.compare(changed(shifted), expected)
        positives += 1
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
        for field in sorted(module.VALUE_FIELDS):
            reject(lambda: module.compare(changed(lambda value: value.update({field: 'changed'})), expected))
        for field in sorted(module.EVENT_FIELDS):
            reject(lambda: module.compare(changed(lambda value:
                value['events'][0].update({field: 'changed'})), expected))
        for field in sorted(module.LOG_FIELDS):
            reject(lambda: module.compare(changed(lambda value:
                value['logs'][0].update({field: 'changed'})), expected))
        for invalid in [True, 11.0]:
            reject(lambda: module.compare(changed(lambda value:
                value['rows'][0].__setitem__(0, invalid)), expected))
        reject(lambda: module.compare(changed(lambda value:
            value['events'][0].update(started_nanos=True)), expected))
        reject(lambda: module.compare(changed(lambda value:
            value['events'][0].update(ended_nanos=0)), expected))
        for old, new in [
            ('tv_nsec:', 'invalid_nsec:'), ('started_at:', 'invalid_start:'),
            ('execution_outcome: Some(Success)', 'execution_outcome: Some(Failure)'),
            ('backend: "sqlite"', 'backend: "other"'),
            ('params: [I64(0)', 'params: [U64(0)'),
            ('intent_redactions: SqlIntentRedactions { count: 1 }',
             'intent_redactions: SqlIntentRedactions { count: 0 }'),
            ('parameter_policies: [Plain, Masked]', 'parameter_policies: [Plain, Plain]'),
            ('%private school%', '%changed school%'),
            ('result_count: Some(2)', 'result_count: Some(3)'),
            ('statements: []', 'statements: [changed]')]:
            job.require(old in expected['cases'][event_index]['value']['events'][0]['metadata'],
                        'Apply each corruption to an actual original metadata field')
            reject(lambda: module.compare(changed(lambda value:
                value['events'][0].update(metadata=value['events'][0]['metadata'].replace(old, new))), expected))
        for key, value in [('input', expected['input'] + '\n'),
                           ('cases', expected['cases'][:-1]),
                           ('cases', list(reversed(expected['cases'])))]:
            reject(lambda: module.compare(dict(expected, **{key: value}), expected))
        clock_literal = ('started_at: SystemTime { tv_sec: 1, tv_nsec: 2 }, '
                         'ended_at: SystemTime { tv_sec: 1, tv_nsec: 3 }')

        def inject(value):
            event = value['events'][0]
            event['metadata'] = event['metadata'].replace('backend_request_id: None',
                'backend_request_id: Some(' + json.dumps(clock_literal) + ')')
        injected = changed(inject)
        module.compare(injected, injected)
        reject(lambda: module.compare(changed(lambda value: (
            inject(value), value['events'][0].update(metadata=value['events'][0]['metadata'].replace(
                'tv_sec: 1, tv_nsec: 2', 'tv_sec: 1, tv_nsec: 9')))), injected))
        literal_frame = 'Text(' + json.dumps(module.RUST_FRAME) + ')'
        job.require(module.native_metadata(literal_frame) == (literal_frame, 0),
                    'Do not rewrite native-looking operation names inside string values')
        positives += 2
        with tempfile.TemporaryDirectory(prefix='teaql_metadata_corpus_controls_') as directory:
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
        job.require(module.canonical(original) == before, 'Retain all raw original evidence')
    print(json.dumps(dict(complete=True, optimized=bool(sys.flags.optimize),
        direct_and_imported=True, valid_checks=positives, rejected_corruptions=rejected)))


if __name__ == '__main__':
    main()
