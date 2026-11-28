"""Actual configured JSON models and generated typed batch observations."""
import json

from generated_query_oracle import validate_binding
from generated_model_json_oracle import CORPUS, CORPUS_SHA256
from run_generator_compiler import ROOT, BASE, load_worker

CONFIGURATIONS = {
    'SnakeCase': ('m6_json_configuration_snake_original_worker.json', 'ed880c1231a5bc29c349bfdd1bb96ba41bc7abcbcfc788704c770a21592233a3'),
    'PascalCase': ('m6_json_configuration_pascal_original_worker.json', 'a3b47c3c884760abd3fc34c4e43f6569356c5e57eaf32109c06915e98e62245d'),
}
BATCH_ORIGINAL = BASE / 'm6_json_batch_original_worker.json'
BATCH_ORIGINAL_SHA256 = '31ec8aa94f604f8c6785c14206d25525630a20c4b22a368d2908f05cd95c5e96'
BATCH_CORPUS = ROOT / 'tests/parity/generated_json_batch_corpus_8_2_0.json'
BATCH_CORPUS_SHA256 = 'd1cc723be9cc3083082c82d16ea0a5511de0d01bf9778ca55f8c2b963751651b'


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def _binding(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete compiler records and observer bytes')
    probe = validate_binding(oracle, reference, source)
    for key in ['model_sha256', 'references_before', 'configuration', 'native_metadata']:
        job.require(canonical(oracle[key]) == canonical(reference[key]), 'Preserve the exact generated model binding')
    return job, probe['observation']


def _original(job, oracle, path, checksum):
    data = path.read_bytes()
    job.require(job.sha(data) == checksum and canonical(oracle) == canonical(job.strict_json(data)),
                'Preserve the complete measured original JSON observation')


def _corpus(job, values, path, checksum, count, schema):
    data = path.read_bytes()
    job.require(job.sha(data) == checksum, 'Preserve the complete shared JSON input')
    fixtures = job.strict_json(data)
    job.require(fixtures['schema'] == schema and len(fixtures['cases']) == count,
                'Require the complete declared JSON corpus')
    job.require(type(values) is dict
        and set(values) == {'input', 'defaultProfile', 'mappings', 'aliases', 'cases'}
        and values['input'] == data.decode('utf-8') and type(values['cases']) is list
        and [row['id'] for row in values['cases']] == [row['id'] for row in fixtures['cases']],
        'Retain every complete observation and its exact shared input')


def configuration_observations(oracle, reference, source):
    job, values = _binding(oracle, reference, source)
    job.require(type(values) is dict and values.get('defaultProfile') in CONFIGURATIONS,
                'Require the actual configured generated naming profile')
    filename, checksum = CONFIGURATIONS[values['defaultProfile']]
    _original(job, oracle, BASE / filename, checksum)
    _corpus(job, values, CORPUS, CORPUS_SHA256, 143, 'teaql.cpp.generated_model_json_cases.v1')
    for row in values['cases']:
        result = row['result']
        job.require(type(row) is dict and set(row) == {'id', 'result'}
            and type(result) is dict and set(result) == {'ok', 'phase', 'value', 'text', 'wire', 'human'}
            and type(result['ok']) is bool and result['phase'] in ['decode', 'encode', 'roundtrip'],
            'Retain complete configured codec outcomes')
        if result['ok']:
            job.require(result['phase'] == 'roundtrip' and type(result['text']) is str
                and result['wire'] is None and result['human'] is None
                and canonical(job.strict_json(result['text'])) == canonical(result['value']),
                'Keep exact configured serialization and JSON scalar types')
        else:
            job.require(result['phase'] != 'roundtrip' and result['value'] is None
                and result['text'] is None and type(result['wire']) is dict
                and type(result['human']) is str, 'Keep complete configured JSON failures')
    return values


def batch_observations(oracle, reference, source):
    job, values = _binding(oracle, reference, source)
    _original(job, oracle, BATCH_ORIGINAL, BATCH_ORIGINAL_SHA256)
    _corpus(job, values, BATCH_CORPUS, BATCH_CORPUS_SHA256, 102, 'teaql.cpp.generated_json_batch_cases.v1')
    job.require(values['defaultProfile'] == 'CamelCase', 'Keep the generated batch model configuration')
    for row in values['cases']:
        result = row['result']
        job.require(type(row) is dict and set(row) == {'id', 'result'}
            and type(result) is dict and set(result) == {'ok', 'phase', 'values', 'texts', 'wire', 'human'}
            and type(result['ok']) is bool and result['phase'] in ['decode', 'encode', 'roundtrip'],
            'Retain every complete typed batch result')
        if result['ok']:
            job.require(result['phase'] == 'roundtrip' and type(result['texts']) is list
                and type(result['values']) is list and len(result['texts']) == len(result['values'])
                and result['wire'] is None and result['human'] is None,
                'Retain array order, count and complete batch serialization')
            for text, value in zip(result['texts'], result['values']):
                job.require(type(text) is str and canonical(job.strict_json(text)) == canonical(value),
                    'Keep every typed entity and exact serialization text')
        else:
            job.require(result['phase'] != 'roundtrip' and result['texts'] is None
                and result['values'] is None and type(result['wire']) is dict
                and type(result['human']) is str, 'Keep complete batch failures and indexed locations')
    return values
