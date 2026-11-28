"""Bind complete nullable candidate results and their full input ancestry."""
import collections
import copy
import json

import generated_candidates_oracle as parent
from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_generated_nullable_candidates_availability_original_worker.json'
ORIGINAL_SHA256 = 'ed8e1278b0dd1e1e11748a602b3732f71cc716c678d547fd37f0816e922e16a8'
CORPUS = ROOT / 'tests/parity/generated_nullable_candidates_corpus_8_2_0.json'
CORPUS_SHA256 = 'bf55c76a7ef5479e5caf3f563ad04ec729e1f2c14821657c5a49f6afd5cd4dee'
NATIVE_CALLS = dict(parent.NATIVE_CALLS, **{'get_status_id()': 'getStatusId()'})
COUNTS = {'model': 192, 'query': 136, 'sqlite': 72, 'save': 48}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def fixtures():
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Preserve the complete nullable candidate corpus')
    data = job.strict_json(raw)
    base, inherited = parent.fixtures()
    job.require(data['schema'] == 'teaql.cpp.generated_nullable_candidates_cases.v1'
        and data['historical_expected_results_used'] is False
        and ROOT / data['base_input_artifact'] == parent.CORPUS
        and job.sha(base) == data['base_input_sha256'], 'Preserve complete candidate input ancestry')
    expected = copy.deepcopy(inherited)
    for loaded, prefix in [(True, 'model_null'), (False, 'model_missing_null')]:
        for model in ['document', 'person']:
            for candidate in ['none', 'draft', 'in_progress', 'done']:
                for repeat in [False, True]:
                    expected.append(dict(id=f'{prefix}/{model}/{candidate}/{int(repeat)}',
                        input=dict(op='model', model=model, loaded=loaded, id=None,
                                   candidate=candidate, repeat=repeat)))
    for op in ['query', 'sqlite']:
        for model in ['document', 'person']:
            for entry in ['normal', 'minimal']:
                for candidate in ['unknown', 'known']:
                    expected.append(dict(id=f'{op}_nullability/{model}/{entry}/{candidate}',
                        input=dict(op=op, model=model, field='status_nullability',
                            candidate=candidate, negative=False, entry=entry, repeat=False)))
    for model in ['document', 'person']:
        for entry in ['normal', 'minimal']:
            for fault in ['none', 'conflict', 'trigger']:
                expected.append(dict(id=f'save_null_noop/{model}/{entry}/{fault}',
                    input=dict(op='save', model=model, entry=entry, candidate='none', fault=fault)))
    job.require(len(data['cases']) == 448 and canonical(data['cases']) == canonical(expected)
        and collections.Counter(row['input']['op'] for row in data['cases']) == COUNTS,
        'Require every normal, NULL, missing, availability and unchanged-Save branch')
    return raw, data['cases']


def raw_observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete original compiler records and exact observer bytes')
    values = validate_binding(oracle, reference, source)['observation']
    original = ORIGINAL.read_bytes()
    job.require(job.sha(original) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(original)),
        'Keep every complete unchanged original nullable candidate observation')
    corpus, cases = fixtures()
    job.require(type(values) is dict and set(values) == {'input', 'cases'}
        and values['input'] == corpus.decode() and type(values['cases']) is list
        and len(values['cases']) == len(cases), 'Keep exact complete nullable candidate records')
    fields = {'model': {'before', 'after', 'copy'}, 'query': {'filter', 'projection'},
              'sqlite': {'ids', 'error'},
              'save': {'saved', 'error', 'diagnostics', 'before', 'after', 'pending'}}
    for row, case in zip(values['cases'], cases):
        job.require(type(row) is dict and set(row) == {'id', 'value'} and row['id'] == case['id']
            and type(row['value']) is dict and set(row['value']) == fields[case['input']['op']],
            'Keep every ordered nullable model, query, SQLite and Save outcome')
        if case['input']['op'] == 'model':
            for view in row['value'].values():
                job.require(set(view) == {'id', 'idExpression', 'loaded', 'flags', 'expressions', 'changed'}
                    and len(view['flags']) == 3 and len(view['expressions']) == 3,
                    'Retain both optional ID and candidate E observations')
    return values


def observations(oracle, reference, source):
    result = copy.deepcopy(raw_observations(oracle, reference, source))
    _, cases = fixtures()
    for row, case in zip(result['cases'], cases):
        if case['input']['op'] == 'model':
            for view in row['value'].values():
                for value in [*view['expressions'], view['idExpression']]:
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
