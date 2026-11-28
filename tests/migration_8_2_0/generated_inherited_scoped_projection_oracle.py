"""Admit the complete locked generated inherited/configured graph observations."""
import json
from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL=BASE/'m6_generated_inherited_scoped_relation_original_worker.json'
ORIGINAL_SHA256='6af8943d0cb69d666134b44a8f5507af52e9b744efa3e1b65b41a4c9b5481b9c'
CORPUS=ROOT/'tests/parity/generated_inherited_scoped_projection_corpus_8_2_0.json'
CORPUS_SHA256='85616c81ecccdb2bc01d3aaf3ab6ee96b72d10d5dc78aec761517394bab20c10'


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
    job.require(fixtures['schema']=='teaql.cpp.generated_inherited_scoped_projection_cases.v1'
        and len(fixtures['cases'])==2,'Require every inherited/configured graph case')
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
