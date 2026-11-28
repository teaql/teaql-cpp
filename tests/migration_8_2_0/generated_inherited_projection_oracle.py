"""Admit the complete locked generated inherited/configured graph observations."""
import json
from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL=BASE/'m6_generated_inherited_projection_original_worker.json'
ORIGINAL_SHA256='f7a7ddde3425fdd2add16220cd8205679d680d1ae895abdcab7045b3aaa514d3'
CORPUS=ROOT/'tests/parity/generated_inherited_projection_corpus_8_2_0.json'
CORPUS_SHA256='5967f0ccdc73084a848cbec20c769af10e221f1a9137c2f86ac7fd6509774e24'


def canonical(value):
    return json.dumps(value,ensure_ascii=False,sort_keys=True,allow_nan=False)


def observations(oracle,reference,source):
    job=load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete original inherited graph evidence and exact source bytes')
    values=validate_binding(oracle,reference,source)['observation']
    original=ORIGINAL.read_bytes()
    job.require(job.sha(original)==ORIGINAL_SHA256
        and canonical(oracle)==canonical(job.strict_json(original)),
        'Preserve every complete locked inherited graph observation')
    corpus=CORPUS.read_bytes()
    job.require(job.sha(corpus)==CORPUS_SHA256,'Preserve both complete language corpora')
    fixtures=job.strict_json(corpus)
    job.require(fixtures['schema']=='teaql.cpp.generated_inherited_projection_cases.v1'
        and len(fixtures['cases'])==6,'Require every inherited/configured graph case')
    job.require(type(values) is dict and set(values)=={'input','profile','cases'}
        and values['input']==corpus.decode() and values['profile']=='PascalCase'
        and type(values['cases']) is list
        and [row['id'] for row in values['cases']]==[row['id'] for row in fixtures['cases']],
        'Keep the exact input, configured profile and ordered graph outcomes')
    fields={'id','before','after','outcome','beforeRows','beforeView','afterView','checks',
            'resolutions','plans','audits','fixEvidence','stored'}
    for row in values['cases']:
        job.require(type(row) is dict and set(row)==fields
            and type(row['outcome']['ok']) is bool,
            'Keep complete pending state, reads, physical rows, findings and governance')
    return values
