"""Admit complete current candidate observations with application method spellings."""
import collections
import copy
import gzip
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_generated_candidates_full_storage_original_worker.json'
ORIGINAL_SHA256 = 'ee1ed60cacca32d1fc17a20d9048cc2267c3956b9e39248f26060e09ee0988ee'
CORPUS = ROOT / 'tests/parity/generated_candidates_corpus_8_2_0.json'
CORPUS_SHA256 = 'aefb1c3cc7e63e6e593dabaf828b6783a0c4cc2b15b673f57e82ce716c10d5f9'
NATIVE_CALLS = {'status_is_draft()': 'statusIsDraft()',
                'status_is_in_progress()': 'statusIsInProgress()',
                'status_is_done()': 'statusIsDone()', 'try_eval()': 'tryEval()'}
COUNTS = {'model': 160, 'query': 128, 'sqlite': 64, 'save': 36}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def fixtures():
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Keep every current candidate input exact')
    data = job.strict_json(raw)
    job.require(data['schema'] == 'teaql.cpp.generated_candidates_cases.v1'
        and data['historical_expected_results_used'] is False
        and len(data['cases']) == 388,
        'Require the complete historical-input continuation without old expected results')
    historical = (ROOT / data['historical_input_artifact']).read_bytes()
    job.require(job.sha(historical) == data['historical_input_sha256'],
                'Preserve the historical input artifact')
    prior = job.strict_json(gzip.decompress(historical))
    expected = []
    for index, row in enumerate(prior['cases']):
        value = copy.deepcopy(row['input'])
        if value['model'] == 'record':
            value['model'] = 'document'
        expected.append(dict(id=f"{value['op']}/{index:03d}", input=value))
    job.require(canonical(data['cases']) == canonical(expected)
        and collections.Counter(row['input']['op'] for row in data['cases']) == COUNTS,
        'Preserve all historical input branches and their ordering')
    return raw, data['cases']


def raw_observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete original compiler records and exact source bytes')
    values = validate_binding(oracle, reference, source)['observation']
    original = ORIGINAL.read_bytes()
    job.require(job.sha(original) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(original)),
        'Preserve every complete unchanged original candidate observation')
    corpus, cases = fixtures()
    job.require(type(values) is dict and set(values) == {'input', 'cases'}
        and values['input'] == corpus.decode() and type(values['cases']) is list
        and len(values['cases']) == len(cases), 'Keep the exact complete candidate input/output')
    fields = {'model': {'before', 'after', 'copy'}, 'query': {'filter', 'projection'},
              'sqlite': {'ids', 'error'},
              'save': {'saved', 'error', 'diagnostics', 'before', 'after', 'pending'}}
    for row, case in zip(values['cases'], cases):
        job.require(type(row) is dict and set(row) == {'id', 'value'} and row['id'] == case['id']
            and type(row['value']) is dict and set(row['value']) == fields[case['input']['op']],
            'Keep every ordered model, query, SQLite and Save outcome')
    return values


def observations(oracle, reference, source):
    result = copy.deepcopy(raw_observations(oracle, reference, source))
    _, cases = fixtures()
    for row, case in zip(result['cases'], cases):
        if case['input']['op'] == 'model':
            for view in row['value'].values():
                for value in view['expressions']:
                    if value['state'] == 'NotLoaded':
                        for target, key in [(value, 'human'),
                                            (value['wire'], 'originalExpression'),
                                            (value['wire'], 'expressionWithBrokenPoint')]:
                            text = target[key]
                            if text is not None:
                                for rust, cpp in NATIVE_CALLS.items():
                                    text = text.replace(rust, cpp)
                                target[key] = text
    return result
