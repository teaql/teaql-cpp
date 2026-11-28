"""Bind complete catalog/sample observations and validate real-clock instants."""
import copy
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_generated_catalog_sample_callback_original_worker.json'
ORIGINAL_SHA256 = 'fdd0a39637ac83767191eb5e0bd886b2ab704bed44d34e78b47dc819a9eb0db9'
CORPUS = ROOT / 'tests/parity/generated_catalog_sample_corpus_8_2_0.json'
CORPUS_SHA256 = 'd0e597f6ac0985673b9d25f70c756b192701ae656bc134a1d458f538bc17a8e7'
FIELDS = {'id', 'startedAtMillis', 'finishedAtMillis', 'schemaFirst', 'schemaSecond',
          'beforeSamples', 'rounds', 'candidates', 'stored', 'plans', 'audits'}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def comparison(values):
    """Keep raw evidence separate; project only independently observed clock instants."""
    job = load_worker()
    corpus = CORPUS.read_bytes()
    job.require(job.sha(corpus) == CORPUS_SHA256, 'Preserve the complete catalog/sample corpus')
    fixtures = job.strict_json(corpus)
    job.require(fixtures['schema'] == 'teaql.cpp.generated_catalog_sample_cases.v1'
        and len(fixtures['cases']) == 11, 'Require every catalog/sample scene')
    job.require(type(values) is dict and set(values) == {'input', 'cases'}
        and values['input'] == corpus.decode() and type(values['cases']) is list
        and len(values['cases']) == 11,
        'Preserve exact catalog input and complete observations')
    result = copy.deepcopy(values)
    for row, fixture in zip(result['cases'], fixtures['cases']):
        job.require(type(row) is dict and set(row) == FIELDS and row['id'] == fixture['id'],
                    'Keep ordered complete catalog/sample cases')
        start, finish = row['startedAtMillis'], row['finishedAtMillis']
        job.require(type(start) is int and type(finish) is int and 0 < start <= finish,
                    'Require actual positive enclosing real-clock epochs')
        job.require(type(row['audits']) is list, 'Require complete ordered audit events')
        previous = start
        for event in row['audits']:
            job.require(type(event) is dict and set(event) == {
                'kind', 'entity', 'id', 'fields', 'trace', 'governance', 'bootstrap'},
                'Preserve complete safe audit payloads')
            bootstrap = event['bootstrap']
            if bootstrap is not None:
                job.require(type(bootstrap) is dict and set(bootstrap) == {
                    'actor', 'category', 'reason', 'resultingVersion', 'occurredAtMillis'},
                    'Preserve every bootstrap attribution field')
                instant = bootstrap['occurredAtMillis']
                job.require(type(instant) is int and previous <= instant <= finish,
                            'Require bounded nondecreasing actual bootstrap epochs')
                previous = instant
                bootstrap['occurredAtMillis'] = 0
        row['startedAtMillis'] = 0
        row['finishedAtMillis'] = 0
    return result


def observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete original compiler evidence and exact observer bytes')
    values = validate_binding(oracle, reference, source)['observation']
    raw = ORIGINAL.read_bytes()
    job.require(job.sha(raw) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(raw)),
        'Preserve the entire unchanged original catalog/sample execution')
    comparison(values)
    return values
