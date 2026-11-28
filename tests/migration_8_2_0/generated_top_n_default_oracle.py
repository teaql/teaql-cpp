"""Qualify provider-default Top-N while preserving every explicit-threshold case."""
import collections
import copy
import hashlib

from build_generated_top_n_default_corpus import make_corpus
from generated_query_oracle import validate_binding
import generated_top_n_oracle as explicit
from generated_top_n_oracle import (
    canonical, require, project_case, project_event, native_metadata,
    VALUE_FIELDS, LIST_FIELDS, PERSON_FIELDS, ORDER_FIELDS, EVENT_FIELDS, LOG_FIELDS,
    CLOCK_PAIR,
)
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_generated_top_n_default_original_worker.json'
ORIGINAL_SHA256 = 'a104c92b825916dc0a1d76fb1b090e8c22e1a23012ac32e3d51384dbd0f22e62'
CORPUS = ROOT / 'tests/parity/generated_top_n_default_corpus_8_2_0.json'
CORPUS_SHA256 = 'f9eb63c74ecf338459c4ebbb1abcfece132b740ce718de76864ee60d37e5f8ab'
NATIVE_FRAMES = {frame: (entry[0], 1568 if 'select_orders_with' in frame else 320)
                 for frame, entry in explicit.NATIVE_FRAMES.items()}


def inputs():
    job = load_worker()
    raw = CORPUS.read_bytes()
    require(job.sha(raw) == CORPUS_SHA256
        and canonical(job.strict_json(raw)) == canonical(make_corpus()),
        'Preserve all 3,840 explicit/default inputs')
    _, previous = explicit.inputs()
    cases = job.strict_json(raw)['cases']
    require(canonical(cases[:3072]) == canonical(previous)
        and len(cases[3072:]) == 768
        and all(case['input']['threshold'] is None for case in cases[3072:]),
        'Retain every explicit input and omit the threshold call in every added case')
    return raw, cases


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    raw = ORIGINAL.read_bytes()
    require(job.sha(raw) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(raw)),
        'Bind all default-branch observations to their actual unchanged original')
    corpus, cases = inputs()
    require(type(values) is dict and set(values) == {'input', 'cases'}
        and values['input'] == corpus.decode() and len(values['cases']) == len(cases),
        'Require all 3,840 complete original executions')
    previous = job.strict_json(explicit.ORIGINAL.read_bytes())
    previous_values = explicit.observations(previous, previous,
        previous['maintainer_probe']['source'].encode())
    for index, (row, case) in enumerate(zip(values['cases'], cases)):
        projected = project_case(row, case)
        if index < 3072:
            require(canonical(projected) == canonical(project_case(previous_values['cases'][index], case)),
                    'The fresh complete original must preserve every prior explicit-threshold result')
    require(len(cases) == 3840 and all(row['value']['error'] is None for row in values['cases'])
        and sum(len(row['value']['events']) for row in values['cases']) == 6880
        and sum(len(row['value']['logs']) for row in values['cases']) == 3488
        and sum(len(row['value']['physical_sql']) for row in values['cases']) == 6976,
        'Retain all 6,880 callbacks, 3,488 diagnostics and 6,976 physical statements')
    return values


def adapt(values):
    result = copy.deepcopy(values)
    metadata_frames, log_frames = collections.Counter(), collections.Counter()
    for row in result['cases']:
        for event in row['value']['events']:
            event['metadata'], counts = native_metadata(event['metadata'])
            metadata_frames.update(counts)
        for log in row['value']['logs']:
            for index, frame in enumerate(log['trace_chain']):
                if frame in NATIVE_FRAMES:
                    log['trace_chain'][index] = NATIVE_FRAMES[frame][0]
                    log_frames[frame] += 1
    require(dict(metadata_frames) == dict(log_frames)
        == {frame: entry[1] for frame, entry in NATIVE_FRAMES.items()},
        'Adapt only complete 1,568 Orders and 320 Seller frames in each channel')
    return result


def cpp_observations(oracle, reference, source):
    return adapt(observations(oracle, reference, source))


def comparison(actual, expected):
    raw, cases = inputs()
    for values in [actual, expected]:
        require(type(values) is dict and set(values) == {'input', 'cases'}
            and values['input'] == raw.decode() and type(values['cases']) is list
            and len(values['cases']) == len(cases), 'Compare every ordered explicit/default result')
    records = []
    for actual_row, expected_row, case in zip(actual['cases'], expected['cases'], cases):
        current, original = project_case(actual_row, case), project_case(expected_row, case)
        current_bytes, original_bytes = canonical(current).encode(), canonical(original).encode()
        records.append(dict(id=case['id'], equal=current_bytes == original_bytes,
            actual_sha256=hashlib.sha256(current_bytes).hexdigest(),
            expected_sha256=hashlib.sha256(original_bytes).hexdigest(),
            differing_fields=sorted(name for name in VALUE_FIELDS
                if canonical(current['value'][name]) != canonical(original['value'][name]))))
    differing = [record['id'] for record in records if not record['equal']]
    return dict(equal=not differing, cases=records, differing_case_ids=differing,
        retained_prefix=3072, provider_default_cases=768, raw_observations_retained=True,
        physical_clocks_validated=True,
        comparison='Complete graphs, clocks, both observation boundaries and physical SQL are preserved')


def compare(actual, expected):
    result = comparison(actual, expected)
    require(result['equal'] is True, 'Complete default/explicit Top-N observations differ: '
        + str(len(result['differing_case_ids'])) + ' cases')
    return result
