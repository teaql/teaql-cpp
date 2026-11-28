"""Admit the complete locked generated inherited/configured graph observations."""
import json
from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL=BASE/'m6_generated_inherited_graph_prepared_original_worker.json'
ORIGINAL_SHA256='902c1ad9136cbab6343d2353e954cf9cf5cdf5183524a0fc9e072c483f972ac4'
CORPUS=ROOT/'tests/parity/generated_inherited_graph_corpus_8_2_0.json'
CORPUS_SHA256='73d0f10a9dc1f2e5063db02ca10e893da433489bba587c0b01604a8dcec4db12'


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
    job.require(fixtures['schema']=='teaql.cpp.generated_inherited_graph_cases.v1'
        and len(fixtures['cases'])==28,'Require every inherited/configured graph case')
    job.require(type(values) is dict and set(values)=={'input','profile','cases'}
        and values['input']==corpus.decode() and values['profile']=='PascalCase'
        and type(values['cases']) is list
        and [row['id'] for row in values['cases']]==[row['id'] for row in fixtures['cases']],
        'Keep the exact input, configured profile and ordered graph outcomes')
    fields={'id','before','after','outcome','beforeRows','beforeView','afterView','checks',
            'resolutions','plans','audits','fixEvidence','stored','preparation'}
    for row in values['cases']:
        job.require(type(row) is dict and set(row)==fields
            and type(row['outcome']['ok']) is bool,
            'Keep complete pending state, reads, physical rows, findings and governance')
    return values
