"""Keep the new public-model Business-ID observation distinct from the old Record fixture."""
import json

from generated_query_oracle import validate_binding
from generated_business_id_oracle import CORPUS, CORPUS_SHA256
from run_generator_compiler import BASE, load_worker

ORIGINAL = BASE / 'm6_remaining_consumers_business_id_delivery_configured_original_worker.json'
ORIGINAL_SHA256 = '3183797af27a5e7d07341ee056a4045af29c8989645e21a28d0c15f7a8c2c256'
PUBLIC_TEST_KEY = '000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f'


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False, separators=(',', ':'))


def validate_values(values, corpus, fixtures):
    job = load_worker()
    job.require(type(values) is dict and set(values) == {'input', 'definitions', 'constructors', 'cases'}
        and values['input'] == corpus.decode('utf-8') and type(values['cases']) is list
        and [row['id'] for row in values['cases']] == [row['id'] for row in fixtures['cases']]
        and len(values['cases']) == 16 and type(values['definitions']) is list
        and len(values['definitions']) == 2 and type(values['constructors']) is list
        and len(values['constructors']) == 3,
        'Keep every input, definition, constructor and complete Business-ID case')
    fields = {'id', 'before', 'first', 'afterFirst', 'second', 'afterSecond', 'lookup',
              'checks', 'resolutions', 'plans', 'audits', 'fixEvidence', 'beforeRows', 'stored'}
    for row in values['cases']:
        job.require(type(row) is dict and set(row) == fields and type(row['first']) is dict
            and type(row['first']['ok']) is bool
            and (row['second'] is None or type(row['second']['ok']) is bool)
            and all(type(row[key]) is list for key in ['checks', 'resolutions', 'plans', 'audits', 'fixEvidence'])
            and type(row['beforeRows']) is dict and type(row['stored']) is dict,
            'Keep complete lifecycle state, typed outcomes, governance and physical storage')


def observations(oracle, source):
    job = load_worker()
    sealed = ORIGINAL.read_bytes()
    job.require(job.sha(sealed) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(sealed)),
        'Keep the complete newly measured original; never relabel the old Record oracle')
    values = validate_binding(oracle, oracle, source)['observation']
    corpus = CORPUS.read_bytes()
    job.require(job.sha(corpus) == CORPUS_SHA256, 'Keep the unchanged sixteen business inputs')
    fixtures = job.strict_json(corpus)
    job.require(fixtures['schema'] == 'teaql.cpp.generated_business_id_cases.v1',
                'Use the declared complete business corpus')
    validate_values(values, corpus, fixtures)
    return values
