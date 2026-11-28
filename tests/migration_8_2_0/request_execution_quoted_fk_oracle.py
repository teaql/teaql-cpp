"""Apply only the retained quoted-column identity exception to current evidence."""
import copy
import json
import xml.etree.ElementTree as ET

import request_execution_oracle as original
from run_generator_compiler import ROOT, load_worker

BAD_TOKEN = r'"\""order\"""'
DECODE_ERROR = 'graph write error: Line: invalid field order_id: expected an exact unsigned 64-bit integer'
SQL_INPUTS = {
    'tests/support/dynamic_json_schema.sql': 'b11a024137503d0b23f205b478185e09dec7aee74b09c99f1c2cbfdf1c25e226',
    'tests/support/dynamic_json_dataset.sql': 'f3c3983ddfb853fd7a86eba9352e7cb36d434107773836639d46f6673308bd59',
}


def peer_key(case):
    value = dict(case['input'])
    value.pop('minimal')
    return case['family'], original.canonical(value)


def adapt(values, cases):
    job = load_worker()
    result = copy.deepcopy(values)
    job.require([row['id'] for row in result['cases']] == [row['id'] for row in cases],
                'Keep every case before the bounded quoted-column adaptation')
    peers = {peer_key(case): row for case, row in zip(cases, result['cases'])
             if case['input']['minimal']}
    changed, recovered, sql_records = [], [], 0
    for case, row in zip(cases, result['cases']):
        if case['input']['entity'] != 'line' or case['input']['minimal']:
            continue
        affected = False
        for log in row['value']['logs']:
            if BAD_TOKEN not in log['sql']:
                continue
            for field in ['sql', 'debug_sql', 'pretty_sql']:
                job.require(log[field].count(BAD_TOKEN) == 1
                    and log[field].count(BAD_TOKEN + ' AS order_id') == 1,
                    'The original discrepancy must be the exact Line foreign-key projection')
                log[field] = log[field].replace(BAD_TOKEN + ' AS order_id', '"order" AS order_id')
            sql_records += 1
            affected = True
        for index, run in enumerate(row['value']['runs']):
            if run['error'] != DECODE_ERROR:
                continue
            peer = peers[peer_key(case)]
            counterpart = peer['value']['runs'][index]
            job.require(affected and counterpart['error'] is None,
                'Only the broken complete projection may use its successful original id/version peer')
            row['value']['runs'][index] = copy.deepcopy(counterpart)
            recovered.append(dict(id=row['id'], run=index, minimal_counterpart=peer['id']))
        if affected:
            changed.append(row['id'])
    job.require(len(changed) == 913 and sql_records == 962 and len(recovered) == 596,
        'Keep the exact 913 cases, 962 projected SQL records and 596 original decoder failures')
    return result, dict(exception='quoted_fk_column_identity', case_ids=changed,
        sql_records=sql_records, recovered_runs=recovered,
        authority='docs/quoted_fk_compatibility_exception_5_0_6.md',
        current_original_sha256=original.ORIGINAL_SHA256)


def cpp_observations(oracle, reference, source):
    job = load_worker()
    for name, checksum in SQL_INPUTS.items():
        job.require(job.sha((ROOT / name).read_bytes()) == checksum,
                    'Keep the exact physical request schema and business rows')
    model = ROOT / 'tests/migration_8_2_0/models/request_execution.xml'
    job.require(job.sha(model.read_bytes()) == oracle['model_sha256'],
                'Use the original compiled current request model')
    current, historical = ET.fromstring(model.read_bytes()), ET.fromstring(
        (ROOT / 'tests/generator/dynamic_json.xml').read_bytes())
    current.attrib.pop('teaql_rs_generated_symbols')
    current.set('name', historical.get('name'))
    job.require(ET.tostring(current) == ET.tostring(historical),
                'Preserve the authentic modeled fields, relations and storage configuration')
    _, cases = original.inputs()
    values = original.cpp_observations(oracle, reference, source)
    return adapt(values, cases)[0]


def compare(actual, expected):
    original.compare(actual, expected)
