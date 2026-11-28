"""Admit complete generated Business-ID definitions, allocation and graph observations."""
import json
from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_generated_business_id_typed_columns_original_worker.json'
ORIGINAL_SHA256 = '82221aebb563f638deed1150f6fa8d89302293626a885ee013bd3a427e3ead99'
CORPUS = ROOT / 'tests/parity/generated_business_id_corpus_8_2_0.json'
CORPUS_SHA256 = '24f1d88405650d8f860cc32f1721434daa241bba349953d2a22293de96dea1a6'


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require exact original compiler evidence and source bytes')
    values = validate_binding(oracle, reference, source)['observation']
    original = ORIGINAL.read_bytes()
    job.require(job.sha(original) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(original)),
        'Preserve every complete original Business-ID observation')
    corpus = CORPUS.read_bytes()
    job.require(job.sha(corpus) == CORPUS_SHA256, 'Preserve both complete profile corpora')
    fixtures = job.strict_json(corpus)
    job.require(fixtures['schema'] == 'teaql.cpp.generated_business_id_cases.v1'
        and len(fixtures['cases']) == 16, 'Require all generated Business-ID cases')
    job.require(type(values) is dict and set(values) == {'input','definitions','constructors','cases'}
        and values['input'] == corpus.decode('utf-8') and type(values['cases']) is list
        and [row['id'] for row in values['cases']] == [row['id'] for row in fixtures['cases']]
        and type(values['definitions']) is list and len(values['definitions']) == 2
        and type(values['constructors']) is list and len(values['constructors']) == 3,
        'Keep exact input, definitions, typed constructors and ordered case results')
    fields = {'id','before','first','afterFirst','second','afterSecond','lookup','checks',
              'resolutions','plans','audits','fixEvidence','beforeRows','stored'}
    for row in values['cases']:
        job.require(type(row) is dict and set(row) == fields
            and type(row['first']['ok']) is bool
            and (row['second'] is None or type(row['second']['ok']) is bool),
            'Keep complete typed outcomes, findings, stored rows and governance evidence')
    return values
