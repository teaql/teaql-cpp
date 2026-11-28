"""Complete current generated Checker dispatch, Context arguments and findings."""
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_generated_checker_override_original_worker.json'
ORIGINAL_SHA256 = '88f13a22176e6fcd98855dc62bee20014c7fafcdab622aebf68b94e4ceef31d8'
CORPUS = ROOT / 'tests/parity/generated_checker_corpus_8_2_0.json'
CORPUS_SHA256 = '04555a5f086be14ef25e90720d8d7d68d6c3168c8ff0b889c941a0c38b62b2d6'


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete generated Checker compiler records and source bytes')
    values = validate_binding(oracle, reference, source)['observation']
    data = ORIGINAL.read_bytes()
    job.require(job.sha(data) == ORIGINAL_SHA256 and canonical(oracle) == canonical(job.strict_json(data)),
                'Keep the complete measured original Checker execution')
    for key in ['model_sha256', 'references_before', 'configuration', 'native_metadata']:
        job.require(canonical(oracle[key]) == canonical(reference[key]), 'Preserve exact Checker model binding')
    corpus = CORPUS.read_bytes()
    job.require(job.sha(corpus) == CORPUS_SHA256, 'Keep every shared Checker input')
    fixtures = job.strict_json(corpus)
    job.require(fixtures['schema'] == 'teaql.cpp.generated_checker_cases.v1' and len(fixtures['cases']) == 48,
                'Require the complete generated Checker corpus')
    job.require(type(values) is dict and set(values) == {'input', 'cases'}
        and values['input'] == corpus.decode('utf-8') and type(values['cases']) is list
        and [row['id'] for row in values['cases']] == [row['id'] for row in fixtures['cases']],
        'Retain every complete Checker result and exact shared input')
    for row in values['cases']:
        job.require(type(row) is dict and set(row) == {'id', 'values', 'trace', 'managed', 'findings'}
            and type(row['values']) is dict and type(row['trace']) is list
            and all(type(call) is str for call in row['trace'])
            and type(row['managed']) is list and type(row['findings']) is list,
            'Retain final values, callback order, Context metadata and complete findings')
    return values
