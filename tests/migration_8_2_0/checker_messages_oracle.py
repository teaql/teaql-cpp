"""Exact unchanged-original public Checker catalog and presentation observations."""
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'checker_messages_public_original_worker.json'
ORIGINAL_SHA256 = 'eaea5e69d225ddcc95f02a6340965c2779c04c6ab5b65dcd71cca1dbc2e817f6'
CORPUS = ROOT / 'tests/parity/checker_messages_corpus_8_2_0.json'
CORPUS_SHA256 = '4311e48023f591c08bfdbab1c4fb224802b8640b392ee01859e5ad68ae52e046'


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete public Checker compiler records and source bytes')
    values = validate_binding(oracle, reference, source)['observation']
    raw = ORIGINAL.read_bytes()
    job.require(job.sha(raw) == ORIGINAL_SHA256 and canonical(oracle) == canonical(job.strict_json(raw)),
                'Preserve every measured original public Checker operation')
    for key in ['model_sha256', 'references_before', 'configuration', 'native_metadata']:
        job.require(canonical(oracle[key]) == canonical(reference[key]), 'Keep exact public Checker bindings')
    corpus = CORPUS.read_bytes()
    job.require(job.sha(corpus) == CORPUS_SHA256, 'Keep the complete public Checker input corpus')
    fixtures = job.strict_json(corpus)
    job.require(fixtures['schema'] == 'teaql.cpp.checker_message_cases.v1'
        and len(fixtures['cases']) == 253, 'Require every public Checker foundation case')
    job.require(type(values) is dict and set(values) == {'input', 'cases'}
        and values['input'] == corpus.decode('utf-8') and type(values['cases']) is list
        and [row['id'] for row in values['cases']] == [case['id'] for case in fixtures['cases']],
        'Retain every exact input, case identity and observation order')
    for row in values['cases']:
        job.require(type(row) is dict and set(row) == {'id', 'result'} and type(row['result']) is dict,
                    'Keep the complete public Checker result')
    return values
