"""Check retained/default Top-N and both observation boundaries in both Python modes."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile

import generated_top_n_default_oracle as gate
from run_generator_compiler import ROOT, load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run every Top-N admission and comparison control')
    spec = importlib.util.spec_from_file_location('imported_default_top_n_gate', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    original = job.strict_json(gate.ORIGINAL.read_bytes())
    source = (ROOT / 'tests/parity/generated_top_n_default_8_2_0_original.rs').read_bytes()
    positives = rejected = 0

    def reject(function):
        nonlocal rejected
        try:
            function()
        except (ValueError, RuntimeError, TypeError, KeyError):
            rejected += 1
        else:
            raise ValueError('Corrupted generated Top-N evidence was accepted')

    for module in [gate, imported]:
        original_identity = module.canonical(original)
        _, cases = module.inputs()
        values = module.observations(original, original, source)
        expected = module.adapt(values)
        full = module.compare(expected, expected)
        job.require(len(full['cases']) == 3840 and full['differing_case_ids'] == [],
                    'Compare every complete original case through the public decision path')
        positives += 3
        index = next(i for i, row in enumerate(expected['cases']) if row['value']['logs'])
        row, case = expected['cases'][index], cases[index]
        projected = module.canonical(module.project_case(row, case))

        def check_case(transform):
            changed = copy.deepcopy(row)
            transform(changed['value'])
            # This is the exact case projection used by the full-set comparator.
            # Invalid shapes reject there; valid changed values must remain unequal.
            module.require(module.canonical(module.project_case(changed, case)) == projected,
                           'A changed case cannot compare equal after projection')

        for field in sorted(module.VALUE_FIELDS):
            reject(lambda: check_case(lambda value: value.update({field: 'changed'})))
        for field in sorted(module.LOG_FIELDS):
            reject(lambda: check_case(lambda value: value['logs'][0].update({field: 'changed'})))
        for field in sorted(module.LIST_FIELDS):
            reject(lambda: check_case(lambda value: value['result'].update({field: 'changed'})))
        for field in sorted(module.PERSON_FIELDS):
            reject(lambda: check_case(lambda value:
                value['result']['data'][0].update({field: 'changed'})))
        child_index = next(i for i, item in enumerate(expected['cases'])
            if item['value']['result']['data']
            and item['value']['result']['data'][0]['orders']['data'])
        child_row, child_case = expected['cases'][child_index], cases[child_index]
        child_projected = module.canonical(module.project_case(child_row, child_case))
        for field in sorted(module.ORDER_FIELDS):
            changed = copy.deepcopy(child_row)
            changed['value']['result']['data'][0]['orders']['data'][0][field] = 'changed'
            reject(lambda: module.require(
                module.canonical(module.project_case(changed, child_case)) == child_projected,
                'Preserve every selected child field'))
        for invalid in [True, 2.0]:
            reject(lambda: check_case(lambda value:
                value['result']['data'][0].update(id=invalid)))
        for field in sorted(module.EVENT_FIELDS):
            reject(lambda: check_case(lambda value: value['events'][0].update({field: 'changed'})))
        for old, new in [
            ('tv_nsec:', 'invalid_nsec:'), ('started_at:', 'invalid_start:'),
            ('execution_outcome: Some(Success)', 'execution_outcome: Some(Failure)'),
            ('backend: "sqlite"', 'backend: "changed"'),
            ('params: [I64(0)]', 'params: [U64(0)]'),
            ('result_count: Some(1)', 'result_count: Some(2)'),
            ('parameterized_query: Some(', 'parameterized_query: Changed('),
        ]:
            job.require(old in row['value']['events'][0]['metadata'],
                        'Corrupt an actual captured metadata field')
            reject(lambda: check_case(lambda value: value['events'][0].update(
                metadata=value['events'][0]['metadata'].replace(old, new))))
        reject(lambda: check_case(lambda value: value['events'][0].update(started_nanos=True)))
        reject(lambda: check_case(lambda value: value['events'][0].update(ended_nanos=0)))
        reject(lambda: check_case(lambda value: value['physical_sql'].__setitem__(0, 'SELECT changed')))
        event = copy.deepcopy(row['value']['events'][0])
        event['started_nanos'] += 1
        event['ended_nanos'] += 1
        s, sn = divmod(event['started_nanos'], 10**9)
        e, en = divmod(event['ended_nanos'], 10**9)
        event['metadata'] = module.CLOCK_PAIR.sub(
            f'started_at: SystemTime {{ tv_sec: {s}, tv_nsec: {sn} }}, '
            f'ended_at: SystemTime {{ tv_sec: {e}, tv_nsec: {en} }}', event['metadata'])
        job.require(module.project_event(event) == module.project_event(row['value']['events'][0]),
                    'Project only valid shifted physical instants')
        positives += 1
        literal = ('started_at: SystemTime { tv_sec: 1, tv_nsec: 2 }, '
                   'ended_at: SystemTime { tv_sec: 1, tv_nsec: 3 }')
        event = copy.deepcopy(row['value']['events'][0])
        event['metadata'] = event['metadata'].replace('backend_request_id: None',
            'backend_request_id: Some(' + json.dumps(literal) + ')')
        before = module.project_event(event)
        event['metadata'] = event['metadata'].replace('tv_sec: 1, tv_nsec: 2', 'tv_sec: 1, tv_nsec: 9')
        reject(lambda: module.require(module.project_event(event) == before,
                                     'Quoted clock-looking data must remain observable'))
        for frame in module.NATIVE_FRAMES:
            literal = 'Text(' + json.dumps(frame) + ')'
            job.require(module.native_metadata(literal) == (literal, {}),
                        'Do not adapt operation-looking string values')
        positives += 1
        for key, value in [('complete', 1), ('owned_directory_removed', False),
                           ('model_sha256', '0' * 64), ('outcome', 'running')]:
            changed = dict(original)
            changed[key] = value
            reject(lambda: module.observations(changed, original, source))
        for key, value in [('source_sha256', '0' * 64), ('artifacts', {}), ('source', 'changed')]:
            changed = dict(original, maintainer_probe=dict(original['maintainer_probe']))
            changed['maintainer_probe'][key] = value
            reject(lambda: module.observations(changed, original, source))
        reject(lambda: module.observations(original, original, source + b'\n'))
        for key, value in [('input', expected['input'] + '\n'),
                           ('cases', expected['cases'][:-1]),
                           ('cases', list(reversed(expected['cases'])))]:
            reject(lambda: module.compare(dict(expected, **{key: value}), expected))
        changed = dict(expected, cases=list(expected['cases']))
        changed['cases'][0] = copy.deepcopy(expected['cases'][0])
        changed['cases'][0]['value']['result']['data'][0]['id'] += 1
        reject(lambda: module.compare(changed, expected))
        batch_index = next(i for i, item in enumerate(expected['cases'])
            if i >= 3072 and len(item['value']['physical_sql']) > len(item['value']['events']))
        batch_row, batch_case = expected['cases'][batch_index], cases[batch_index]
        batch_projected = module.canonical(module.project_case(batch_row, batch_case))
        job.require(batch_case['input']['threshold'] is None
            and batch_case['input']['logging'] is False
            and len(batch_row['value']['physical_sql']) == len(batch_row['value']['events']) + 1,
            'Observe the actual default provider batch across distinct SQL/executor boundaries')
        positives += 1
        for target in ['physical_sql', 'events']:
            changed = copy.deepcopy(batch_row)
            changed['value'][target].pop()
            reject(lambda: module.require(
                module.canonical(module.project_case(changed, batch_case)) == batch_projected,
                'Neither physical statement nor observer multiplicity may be discarded'))
        for target in ['metadata', 'operator_log']:
            changed = dict(values, cases=list(values['cases']))
            frame = next(iter(module.NATIVE_FRAMES))
            frame_index = next(i for i, item in enumerate(values['cases']) if any(
                frame in event['metadata'] for event in item['value']['events']))
            changed['cases'][frame_index] = copy.deepcopy(values['cases'][frame_index])
            value = changed['cases'][frame_index]['value']
            if target == 'metadata':
                event = next(event for event in value['events'] if frame in event['metadata'])
                event['metadata'] = event['metadata'].replace(frame, frame.replace('(...)', '(changed)'))
            else:
                log = next(log for log in value['logs'] if frame in log['trace_chain'])
                log['trace_chain'][log['trace_chain'].index(frame)] = frame.replace('(...)', '(changed)')
            reject(lambda: module.adapt(changed))
        with tempfile.TemporaryDirectory(prefix='teaql_top_n_controls_') as directory:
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
        job.require(module.canonical(original) == original_identity,
                    'Retain every raw original observation unchanged')
    print(json.dumps(dict(complete=True, optimized=bool(sys.flags.optimize),
        direct_and_imported=True, valid_checks=positives, rejected_corruptions=rejected,
        scope='Full-set admission/decision and the exact imported per-case projection helpers')))


if __name__ == '__main__':
    main()
