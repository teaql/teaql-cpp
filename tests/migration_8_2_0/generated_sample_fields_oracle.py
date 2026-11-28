"""Bind complete current sample-field execution and its independent source boundary."""
import collections
import gzip
import json
from pathlib import Path
import xml.etree.ElementTree as ET

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

CORPUS = ROOT / 'tests/parity/generated_sample_fields_corpus_8_2_0.json'
CORPUS_SHA256 = '66cc6e20cc101610873edd99fc0917e284cdf6ad2d0ab6ea79548fdd07010d83'
ORIGINALS = {
    'temporal': 'd3bd6e3e1993e61d157e00901d5354baf60f18494069229edee1e7fbae135f78',
    'json_runtime': '3b6781244eeab5bb903ea362efc76d49cf770e087196367e0576ca66fd6d85c4',
}
CLOCKS = {
    'temporal': '98c7dad7633d6ea8f0c511d1ed2b5e98d645ea761e308374e37dd0604a6b94db',
    'json_runtime': 'aefda8f1de5bed0b1dcaf50b62f32bdf9b2218011ebebe7deb486ff40ecdd7d1',
}
REFUSAL = BASE / 'm6_generated_sample_fields_json_literal_original_worker.json'
REFUSAL_SHA256 = 'e1831b9c774b28fc62c1fadcb17917b986ecf3b906290c0f2cf9cbf337c84b85'
COUNTS = {'temporal': 45, 'json_runtime': 40}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def fixtures():
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Keep complete current sample stimuli exact')
    data = job.strict_json(raw)
    job.require(data['schema'] == 'teaql.cpp.generated_sample_fields_cases.v1'
        and data['historical_expected_results_used'] is False, 'Require current sample inputs only')
    old_path = ROOT / data['historical_input_artifact']
    job.require(job.sha(old_path.read_bytes()) == data['historical_input_sha256'],
                'Preserve the complete historical input artifact')
    old = job.strict_json(gzip.decompress(old_path.read_bytes()))
    expected = [dict(id=f"{row['input']['kind']}/{index:03d}", input=row['input'])
                for index, row in enumerate(old['cases'])]
    job.require(len(expected) == 85 and canonical(data['cases']) == canonical(expected)
        and collections.Counter(row['input']['kind'] for row in expected) == COUNTS,
        'Preserve all sample seeds, scales, roots, clocks and rounds without old expectations')
    job.require([row['kind'] for row in data['models']] == ['temporal','json_runtime','json_literal'],
                'Keep all executed and source-failure models')
    for model in data['models']:
        old_model, current_model = [ROOT / model[key] for key in ['source_model','model']]
        job.require(job.sha(old_model.read_bytes()) == model['source_model_sha256']
            and job.sha(current_model.read_bytes()) == model['model_sha256'], 'Keep complete model inputs')
        before, after = [ET.fromstring(path.read_bytes()) for path in [old_model,current_model]]
        job.require(after.attrib['teaql_rs_version'] == '8.2.0'
            and after.attrib['teaql_rs_generated_symbols'] == 'true'
            and after.attrib['name'] == 'cpp_sample_fields_' + model['kind'] + '_8_2_0',
            'Use the locked current model configuration')
        for key in ['name','teaql_rs_version','teaql_rs_generated_symbols']:
            before.attrib.pop(key, None)
            after.attrib.pop(key, None)
        def shape(element):
            return [element.tag, element.attrib, [shape(child) for child in element]]
        job.require(shape(before) == shape(after), 'Preserve every authentic sample-field declaration')
    clock = ROOT / data['clock_source']
    job.require(job.sha(clock.read_bytes()) == data['clock_source_sha256'], 'Keep the retained clock shim')
    return raw, data['cases']


def clock_binding(kind):
    job = load_worker()
    path = BASE / f'm6_generated_sample_fields_{kind}_original_clock.json'
    raw = path.read_bytes()
    job.require(job.sha(raw) == CLOCKS[kind], 'Keep exact owned original clock evidence')
    record = job.strict_json(raw)
    job.require(record['schema'] == 'teaql.cpp.current_sample_clock_run.v1'
        and record['complete'] is True and record['owned_directory_removed'] is True
        and not Path(record['owned_directory']).exists()
        and record['clock_source_sha256'] == job.sha(Path(record['clock_source']).read_bytes())
        and record['compiler_sha256'] == job.sha(Path(record['compiler']).read_bytes())
        and record['clock_binary_sha256'] == '59aae9689b2e0609f15d1090d9b923889158c79b198d39eb39c6b64595b5ac00'
        and record['driver_source'] == (ROOT / 'tests/migration_8_2_0/run_sample_clock_probe.py').read_text()
        and [(step['label'],step['exit_code']) for step in record['steps']] == [
            ('clock_compiler_version',0),('clock_compile',0),('qualification',0)],
        'Require terminal pinned compiler/clock execution and owned cleanup')
    return record


def source_boundary(record):
    job = load_worker()
    raw = REFUSAL.read_bytes()
    job.require(job.sha(raw) == REFUSAL_SHA256 and canonical(record) == canonical(job.strict_json(raw)),
                'Preserve the exact complete quoted-JSON source disposition')
    model = ROOT / 'tests/migration_8_2_0/models/generated_sample_fields_json_literal.xml'
    job.require(record['schema'] == job.NATIVE_CAPABILITIES and record['complete'] is True
        and record['outcome'] == 'compiler_refusal' and record['owned_directory_removed'] is True
        and record['publication_directory_removed'] is True
        and record['model_sha256'] == job.sha(model.read_bytes())
        and record['original_sources_before'] == record['original_sources_after']
        and record['references_before'] == record['references_after'] and 'cpp_sources' not in record
        and record['compiler_errors'] == [dict(code='RUST_COMPILER_ERROR',
            message='expected one of `,`, `.`, `?`, or an operator, found `":"fixture`')]
        and [(step['label'],step['exit_code']) for step in record['steps'] if step['label']=='original_compile']
            == [('original_compile',101)],
        'Require the actual quoted-JSON compiler error, not an unrelated failure')
    return record['compiler_errors']


def observation_values(values, raw, cases, kind):
    job = load_worker()
    selected = [case for case in cases if case['input']['kind'] == kind]
    job.require(type(values) is dict and set(values) == {'input','kind','cases'}
        and values['input'] == raw.decode() and values['kind'] == kind
        and type(values['cases']) is list and len(values['cases']) == COUNTS[kind],
        'Require every full current sample-field observation')
    for observed,case in zip(values['cases'],selected):
        value = observed['value']
        job.require(set(observed) == {'id','value'} and observed['id'] == case['id']
            and set(value) == {'wall_millis','system_wall_millis','monotonic_advances','rounds'}
            and type(value['wall_millis']) is int and type(value['system_wall_millis']) is int
            and value['wall_millis'] == value['system_wall_millis'] == case['input']['wall_millis']
            and value['monotonic_advances'] is True
            and len(value['rounds']) == case['input']['rounds'],
            'Admit both actual wall clocks while preserving monotonic execution and every round')
        for round_value in value['rounds']:
            job.require(set(round_value) == {'before','report','after'}, 'Keep full physical snapshots and report')
            for phase in ['before','after']:
                snapshot = round_value[phase]
                job.require(set(snapshot) == {'platform_data','sample_record_data','sample_link_data','autocommit'}
                    and snapshot['autocommit'] is True
                    and all(type(snapshot[table]) is list for table in
                            ['platform_data','sample_record_data','sample_link_data']),
                    'Keep every physical table and transaction cleanup state')
            report = round_value['report']
            job.require((set(report) == {'error'} and type(report['error']) is str and bool(report['error']))
                or (set(report) == {'error','generated','skipped'} and report['error'] is None
                    and type(report['generated']) is dict and type(report['skipped']) is list),
                'Keep genuine sample success, dependency skips and errors distinct')
    return values


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    kind = values['kind']
    job.require(kind in ORIGINALS, 'Require an actual executed sample model')
    path = BASE / f'm6_generated_sample_fields_{kind}_original_worker.json'
    raw_oracle = path.read_bytes()
    job.require(job.sha(raw_oracle) == ORIGINALS[kind]
        and canonical(oracle) == canonical(job.strict_json(raw_oracle)), 'Keep complete fresh original sample outcomes')
    raw,cases = fixtures()
    clock_binding(kind)
    source_boundary(job.strict_json(REFUSAL.read_bytes()))
    return observation_values(values, raw, cases, kind)
