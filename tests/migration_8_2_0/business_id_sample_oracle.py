"""Bind complete original Business-ID sample execution and native Info sources."""
import copy
import gzip
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker
import sample_info_oracle

ORIGINAL = BASE / 'm6_business_id_sample_configured_original_worker.json'
ORIGINAL_SHA256 = '99b6af801810ebafca401213487bdfa85aa2556b47b175f7ddafe837d50b6e3c'
CORPUS = ROOT / 'tests/parity/business_id_sample_configured_corpus_8_2_0.json'
CORPUS_SHA256 = '2a503d09907491bdd5a70c390ddcf463e1c2f8f53566a5fa1f294939245ac6cf'
INFO_TARGET = 'cpp_business_id_variants_8_2_0_core::sample_data'
CPP_TARGET = 'cpp_business_id_variants_8_2_0::sample_data'
LOG_FIELDS = {'context', 'operation', 'sql', 'params', 'comment', 'purpose',
    'audit_reason', 'trace', 'trace_chain', 'debug_sql', 'pretty_sql',
    'result_count', 'result_type', 'affected_rows', 'summary'}
PHYSICAL = {'tenant', 'receipt', 'ticket', 'ids', 'allocations', 'autocommit'}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def inputs():
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Preserve the complete configured sample corpus')
    data = job.strict_json(raw)
    archive = ROOT / 'tests/parity/business_sample_5_0_6_cases.json.gz'
    job.require(data['schema'] == 'teaql.cpp.business_id_sample_cases.v1'
        and data['observation_context'] == {'trace_id': 'business_sample', 'user_identifier': 'fixture'}
        and job.sha(archive.read_bytes()) == data['historical_inputs_sha256'][str(archive.relative_to(ROOT))],
        'Keep the exact historical inputs and explicit diagnostic labels')
    old = job.strict_json(gzip.decompress(archive.read_bytes()))
    job.require(canonical(data['cases']) == canonical([
        dict(id=f'business_sample_{index:03d}', input=row['input'])
        for index, row in enumerate(old['cases'])])
        and len(data['cases']) == 128
        and sum(row['input']['rounds'] for row in data['cases']) == 200,
        'Keep all 128 original input combinations and 200 ordered sample calls')
    return raw, data['cases']


def observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete compiler receipts and exact original observer bytes')
    values = validate_binding(oracle, reference, source)['observation']
    original = ORIGINAL.read_bytes()
    job.require(job.sha(original) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(original)),
        'Preserve every complete fresh original sample observation')
    corpus, cases = inputs()
    job.require(type(values) is dict and set(values) == {'input', 'family', 'cases'}
        and values['input'] == corpus.decode() and values['family'] == 'full'
        and [row['id'] for row in values['cases']] == [row['id'] for row in cases],
        'Require every ordered original sample input and complete result')
    for row, fixture in zip(values['cases'], cases):
        value = row['value']
        job.require(type(row) is dict and set(row) == {'id', 'value'}
            and type(value) is dict and set(value) == {'schema_error', 'schema_before',
                'schema_stored', 'prepared', 'rounds', 'after_close'}
            and value['schema_error'] is None
            and len(value['rounds']) == fixture['input']['rounds'],
            'Keep complete schema, prepared, round and close states')
        for key in ['schema_before', 'schema_stored', 'prepared', 'after_close']:
            job.require(type(value[key]) is dict and set(value[key]) == PHYSICAL
                and type(value[key]['autocommit']) is bool,
                'Retain every physical business/ID/allocation table and transaction state')
        for call in value['rounds']:
            job.require(type(call) is dict and set(call) == {'before', 'report', 'after',
                'logs', 'messages', 'source_records', 'audits', 'fix_evidence'}
                and set(call['before']) == set(call['after']) == PHYSICAL
                and call['messages'] == [record['message'] for record in call['source_records']],
                'Keep complete sample outcomes, audit, Fix, Info and stored state')
            for entry in call['logs']:
                job.require(type(entry) is dict and set(entry) == LOG_FIELDS,
                            'Keep all fifteen SQL fields and both complete trace vectors')
            for record in call['source_records']:
                job.require(type(record) is dict and set(record) == {'level', 'target', 'message'}
                    and record['level'] == 'INFO' and record['target'] == INFO_TARGET,
                    'Preserve every actual original Info record')
        job.require(canonical(value['after_close']) == canonical(value['rounds'][-1]['after']),
                    'Context drop must preserve the fully observed committed physical state')
    return values


def cpp_observations(oracle, reference, source):
    values = copy.deepcopy(observations(oracle, reference, source))
    for case in values['cases']:
        for call in case['value']['rounds']:
            for record in call['source_records']:
                record['target'] = CPP_TARGET
    return values


def comparison(actual, expected):
    return sample_info_oracle.comparison(actual, expected)
