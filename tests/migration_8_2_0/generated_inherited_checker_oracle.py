"""Admit complete public Context checks of generated inherited models."""
import json
from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL=BASE/'m6_generated_inherited_checker_original_worker.json'
ORIGINAL_SHA256='c93ea6018fb2e6e50bb250163814c6c3fea3c3a516230b447dc7a59446b9a074'
CORPUS=ROOT/'tests/parity/generated_inherited_checker_corpus_8_2_0.json'
CORPUS_SHA256='92e7f60201934259748304614322826d3191594b44538586a7709fedef143d3c'


def canonical(value):
    return json.dumps(value,ensure_ascii=False,sort_keys=True,allow_nan=False)


def observations(oracle,reference,source):
    job=load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require exact original inherited Checker evidence and source bytes')
    values=validate_binding(oracle,reference,source)['observation']
    original=ORIGINAL.read_bytes()
    job.require(job.sha(original)==ORIGINAL_SHA256
        and canonical(oracle)==canonical(job.strict_json(original)),
        'Keep every complete original Context Checker observation')
    corpus=CORPUS.read_bytes()
    job.require(job.sha(corpus)==CORPUS_SHA256,'Keep every root/child and language case')
    fixtures=job.strict_json(corpus)
    job.require(fixtures['schema']=='teaql.cpp.generated_inherited_checker_cases.v1'
        and len(fixtures['cases'])==16,'Require all inherited Checker scenarios')
    job.require(type(values) is dict and set(values)=={'input','cases'}
        and values['input']==corpus.decode() and type(values['cases']) is list
        and [row['id'] for row in values['cases']]==[row['id'] for row in fixtures['cases']],
        'Keep complete input and ordered Context check outcomes')
    for row in values['cases']:
        job.require(type(row) is dict and set(row)=={'id','ok','error','before','after',
            'checks','resolutions','fixEvidence'} and type(row['ok']) is bool,
            'Keep complete values, findings, callback order and Fix evidence')
    return values
