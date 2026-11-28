"""Admit all current configured-type sample observations with exact compiler bindings."""
import collections
import gzip
import json
import re
import xml.etree.ElementTree as ET

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

CORPUS = ROOT / 'tests/parity/generated_sample_types_corpus_8_2_0.json'
CORPUS_SHA256 = '501029f3f1b6f33b4f2bc52bcb86be37d6cdbe302a76a63bb0f3ab369be68812'
WORKER_SHA256 = 'bef57dc7abcfb5f9ec9c1b69a28e73ead33537863825a781c8393b537d1bb7ae'
ORIGINALS = {
    'equivalent_integer': '4b93c80041a7619eb43b53f7caa8278d7e5f5eb3b17a36d34ced6c6022fb657a',
    'equivalent_string_alias': '3b9b4b94ac8ebcc3da3135f242efea4dbe27fabb7f72538c2ed5172f8ae4053e',
    'field_parameter': 'aef784ef13f06819695ce8c15858e3c43f814d57a905e755b8a6f02b5fd8616c',
    'numeric_alias': '5993e210aff7ddcffe2a0492b0ab400c01c6e9d2b819d01cf53ae99b9d34fdde',
    'string_alias': '5d6a64fcf9bafe784dacb6acec5897f54c73fed1036fd9b165038280f07e4656',
    'unsigned_recipe': '968eb6da97f40cb8d38fc0ff477b35620f7471d59165edc1156cfa9f3e8ae9fd',
}
TABLES = {'platform_data','priority_data','sample_item_data','autocommit'}
LOG_FIELDS = {'context','operation','sql','params','comment','purpose','audit_reason',
    'trace','trace_chain','debug_sql','pretty_sql','result_count','result_type','affected_rows','summary'}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def fixtures():
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Keep the complete current configured-type corpus')
    data = job.strict_json(raw)
    job.require(data['schema'] == 'teaql.cpp.generated_sample_types_cases.v1'
        and data['historical_expected_results_used'] is False, 'Use current inputs without historical expectations')
    previous = ROOT / data['historical_input_artifact']
    job.require(job.sha(previous.read_bytes()) == data['historical_input_sha256'], 'Keep exact old input provenance')
    previous = job.strict_json(gzip.decompress(previous.read_bytes()))
    expected = [dict(id=f"{row['input']['case']}/{index:03d}",input=row['input'])
                for index,row in enumerate(previous['cases'])]
    job.require(len(expected) == 360 and canonical(data['cases']) == canonical(expected)
        and collections.Counter(row['input']['case'] for row in expected) == dict.fromkeys(ORIGINALS,60)
        and [model['kind'] for model in data['models']] == list(ORIGINALS),
        'Keep all six complete configurations and ordered execution stimuli')
    for model in data['models']:
        paths = [ROOT / model[key] for key in ['source_model','model']]
        job.require(all(job.sha(path.read_bytes()) == model[key] for path,key in
            zip(paths,['source_model_sha256','model_sha256'])), 'Preserve both authentic model identities')
        before,after = [ET.fromstring(path.read_bytes()) for path in paths]
        job.require(after.attrib['name'] == 'cpp_sample_types_' + model['kind'] + '_8_2_0'
            and after.attrib['teaql_rs_version'] == '8.2.0' and after.attrib['teaql_rs_generated_symbols'] == 'true',
            'Use only the current locked model configuration')
        for key in ['name','teaql_rs_version','teaql_rs_generated_symbols']:
            before.attrib.pop(key,None)
            after.attrib.pop(key,None)
        def shape(element):
            return [element.tag,element.attrib,[shape(child) for child in element]]
        job.require(shape(before) == shape(after), 'Preserve every type definition, field parameter and constant')
    return raw,data['cases']


def compiler_inputs(oracle):
    job = load_worker()
    job.require(oracle['maintenance_sqlite_observer'] is True and oracle['worker_sha256'] == WORKER_SHA256,
                'Require the qualified explicit maintenance SQLite capability')
    artifacts = oracle['maintainer_probe']['artifacts']
    job.require(type(artifacts) is dict and len(artifacts) == 6
        and all(type(path) is str and re.fullmatch('[0-9a-f]{64}',checksum)
                for path,checksum in artifacts.items()), 'Bind all six actual original dependency artifacts')
    expected = {'domain','teaql_core','serde_json','teaql_runtime','teaql_provider_sqlite','rusqlite'}
    for label in ['observer_compile','configuration_observer_compile','scalar_observer_compile',
                  'native_metadata_observer_compile','maintainer_probe_compile']:
        steps = [step for step in oracle['steps'] if step['label'] == label]
        job.require(len(steps) == 1 and steps[0]['exit_code'] == 0, 'Require terminal original observer compilation')
        command = steps[0]['command']
        aliases = [command[index+1].split('=',1) for index,value in enumerate(command) if value=='--extern']
        job.require(len(aliases) == 6 and {name for name,path in aliases} == expected
            and {path for name,path in aliases} == set(artifacts), 'Use the identical complete original artifact set')
    return artifacts


def snapshot(value):
    job = load_worker()
    job.require(type(value) is dict and set(value) == TABLES and value['autocommit'] is True,
                'Retain all physical tables and transaction cleanup')
    for table in TABLES - {'autocommit'}:
        entry = value[table]
        job.require(set(entry) == {'present','rows'} and type(entry['present']) is bool
            and type(entry['rows']) is list and (entry['present'] or not entry['rows']),
            'Distinguish a missing table from an empty existing table')


def observation_values(values, raw, cases, kind):
    job = load_worker()
    selected = [case for case in cases if case['input']['case'] == kind]
    job.require(type(values) is dict and set(values) == {'input','kind','cases'}
        and values['input'] == raw.decode() and values['kind'] == kind
        and type(values['cases']) is list and len(values['cases']) == len(selected) == 60,
        'Preserve all current configured-type inputs and results')
    for observed,case in zip(values['cases'],selected):
        value = observed['value']
        job.require(set(observed) == {'id','value'} and observed['id'] == case['id']
            and set(value) == {'schema_error','schema_stored','rounds'}, 'Keep complete schema and execution records')
        snapshot(value['schema_stored'])
        job.require((value['schema_error'] is None and len(value['rounds']) == case['input']['rounds'])
            or (type(value['schema_error']) is str and bool(value['schema_error']) and value['rounds'] == []),
            'A source schema failure cannot establish sample execution')
        for round_value in value['rounds']:
            job.require(set(round_value) == {'before','after','report','logs'}, 'Keep every row/report/SQL outcome')
            snapshot(round_value['before'])
            snapshot(round_value['after'])
            report = round_value['report']
            job.require((set(report) == {'error'} and type(report['error']) is str and bool(report['error']))
                or (set(report) == {'error','generated','skipped'} and report['error'] is None
                    and type(report['generated']) is dict and type(report['skipped']) is list),
                'Keep successful reports and real failures distinct')
            job.require(type(round_value['logs']) is list, 'Keep actual ordered SQL entries')
            for entry in round_value['logs']:
                job.require(set(entry) == LOG_FIELDS and type(entry['params']) is list
                    and all(type(entry[key]) is str for key in
                        ['context','operation','sql','trace','trace_chain','debug_sql','pretty_sql','summary']),
                    'Retain all non-clock SQL fields, bindings, intent and both trace vectors')
    return values


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle,reference,source)['observation']
    kind = values['kind']
    job.require(kind in ORIGINALS and type(ORIGINALS[kind]) is str,
                'Require a complete qualified current original model')
    path = BASE / f'm6_generated_sample_types_{kind}_sqlite_original_worker.json'
    original = path.read_bytes()
    job.require(job.sha(original) == ORIGINALS[kind]
        and canonical(oracle) == canonical(job.strict_json(original)), 'Keep complete fresh original behavior exact')
    compiler_inputs(oracle)
    raw,cases = fixtures()
    return observation_values(values,raw,cases,kind)
