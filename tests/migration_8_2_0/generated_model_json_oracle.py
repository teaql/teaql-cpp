"""Complete public generated model JSON observations with no spelling adaptation."""
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_generated_json_corrected_original_worker.json'
ORIGINAL_SHA256 = '798a4f83899f792838d9fcbca0a103c49e778ebc5108618fd431a32333914aa3'
CORPUS = ROOT / 'tests/parity/generated_model_json_corpus_8_2_0.json'
CORPUS_SHA256 = '3126eadcea495524a923f3758990cf2a3e813b2d9a15e64809a8f36bc7a4d858'


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete compiler records and observer bytes')
    probe = validate_binding(oracle, reference, source)
    data = ORIGINAL.read_bytes()
    job.require(job.sha(data) == ORIGINAL_SHA256 and canonical(oracle) == canonical(job.strict_json(data)),
                'Preserve the complete measured original generated JSON result')
    for key in ['model_sha256', 'references_before', 'configuration', 'native_metadata']:
        job.require(canonical(oracle[key]) == canonical(reference[key]), 'Preserve the exact JSON model binding')
    corpus = CORPUS.read_bytes()
    job.require(job.sha(corpus) == CORPUS_SHA256, 'Preserve the complete shared generated JSON input')
    fixtures = job.strict_json(corpus)
    job.require(fixtures['schema'] == 'teaql.cpp.generated_model_json_cases.v1'
        and type(fixtures['cases']) is list and len(fixtures['cases']) == 143,
        'Require the complete generated JSON corpus')
    values = probe['observation']
    job.require(type(values) is dict
        and set(values) == {'input', 'defaultProfile', 'mappings', 'aliases', 'cases'}
        and values['input'] == corpus.decode('utf-8')
        and values['defaultProfile'] == 'CamelCase'
        and type(values['cases']) is list
        and [row['id'] for row in values['cases']] == [row['id'] for row in fixtures['cases']],
        'Retain every complete generated JSON record and exact input bytes')
    for row in values['cases']:
        job.require(type(row) is dict and set(row) == {'id', 'result'}, 'Retain the complete JSON record')
        result = row['result']
        job.require(type(result) is dict
            and set(result) == {'ok', 'phase', 'value', 'text', 'wire', 'human'}
            and type(result['ok']) is bool and result['phase'] in ['decode', 'encode', 'roundtrip'],
            'Keep typed success and complete codec outcomes')
        if result['ok']:
            job.require(result['phase'] == 'roundtrip' and type(result['text']) is str
                and result['wire'] is None and result['human'] is None
                and canonical(job.strict_json(result['text'])) == canonical(result['value']),
                'Keep both exact serialization text and its typed JSON value')
        else:
            job.require(result['phase'] != 'roundtrip' and result['value'] is None
                and result['text'] is None and type(result['wire']) is dict
                and type(result['human']) is str,
                'Keep the exact structured and rendered JSON failure')
    return values
