"""Complete actual generated graph Save, Policy and post-commit audit records."""
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_generated_graph_save_original_worker.json'
ORIGINAL_SHA256 = 'dc1d641d59b04cc027346c296e752446ea62c266a3e3812c6864d283cd502506'
CORPUS = ROOT / 'tests/parity/generated_graph_save_corpus_8_2_0.json'
CORPUS_SHA256 = '91c4ec915317b662f6b5e964156e6c156eadb45aab58d617dc59bb77e244ef0f'


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete generated graph compiler records and source bytes')
    values = validate_binding(oracle, reference, source)['observation']
    data = ORIGINAL.read_bytes()
    job.require(job.sha(data) == ORIGINAL_SHA256 and canonical(oracle) == canonical(job.strict_json(data)),
                'Keep the entire measured original graph execution')
    for key in ['model_sha256', 'references_before', 'configuration', 'native_metadata']:
        job.require(canonical(oracle[key]) == canonical(reference[key]), 'Preserve exact graph model binding')
    corpus = CORPUS.read_bytes()
    job.require(job.sha(corpus) == CORPUS_SHA256, 'Keep every shared graph operation')
    fixtures = job.strict_json(corpus)
    job.require(fixtures['schema'] == 'teaql.cpp.generated_graph_save_cases.v1'
                and len(fixtures['cases']) == 12, 'Require the complete mixed graph corpus')
    job.require(type(values) is dict and set(values) == {'input', 'cases'}
        and values['input'] == corpus.decode('utf-8') and type(values['cases']) is list
        and [row['id'] for row in values['cases']] == [row['id'] for row in fixtures['cases']],
        'Retain every graph result and the exact shared input')
    for row in values['cases']:
        job.require(type(row) is dict and set(row) == {'id', 'outcome', 'checks', 'resolutions',
            'plans', 'audits', 'fixEvidence', 'stored'} and type(row['outcome']) is dict
            and type(row['stored']) is dict and all(type(row[key]) is list for key in
                ['checks', 'resolutions', 'plans', 'audits', 'fixEvidence']),
            'Retain complete graph outcomes, callbacks, plans, audits, Fix evidence and storage')
    return values
