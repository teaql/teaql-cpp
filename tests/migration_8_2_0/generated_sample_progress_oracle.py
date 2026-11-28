"""Admit current complete inherited sample outcomes and actual original Info records."""
import copy
import gzip
import json
import re
import xml.etree.ElementTree as ET

from generated_query_oracle import validate_binding
from generated_sample_types_oracle import LOG_FIELDS
from run_generator_compiler import ROOT, BASE, load_worker

CORPUS = ROOT / 'tests/parity/generated_sample_progress_corpus_8_2_0.json'
CORPUS_SHA256 = 'dda6c032e37ef312a8cc8b38303043ef065e3e824431b5a69c8fae00ba97f0c2'
ORIGINAL = BASE / 'm6_generated_sample_progress_original_worker.json'
ORIGINAL_SHA256 = 'e847533201553541bfe7cca12b9a37b5373559406192fa1d27f54d24c1ad58a3'
WORKER_SHA256 = '0b44c898cf25ad2e9f366a26ea5680bb143475ebddb914353d9c55adbe9e41dc'
TABLES = {'platform', 'school', 'academy', 'research', 'ids', 'autocommit'}
TARGET = 'cpp_sample_progress_8_2_0_core::sample_data'


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def fixtures():
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Keep complete current inherited and progress inputs')
    data = job.strict_json(raw)
    job.require(data['schema'] == 'teaql.cpp.generated_sample_progress_cases.v1'
        and data['historical_expected_results_used'] is False
        and [(g['family'], g['count']) for g in data['groups']] == [('inherited', 92), ('progress', 40)],
        'Keep every authentic historical family without historical expected results')
    expected = []
    for group in data['groups']:
        path = ROOT / group['historical_input_artifact']
        job.require(job.sha(path.read_bytes()) == group['historical_input_sha256'],
                    'Retain exact historical stimulus provenance')
        rows = job.strict_json(gzip.decompress(path.read_bytes()))['cases']
        job.require(len(rows) == group['count'], 'Keep all inherited and progress combinations')
        expected.extend(dict(id=f"{group['family']}/{index:03d}", family=group['family'], input=row['input'])
                        for index, row in enumerate(rows))
    job.require(len(expected) == 132 and canonical(data['cases']) == canonical(expected),
                'Retain all original module/root/scale/seed/round/failure/log selections')
    paths = [ROOT / data[name] for name in ['source_model', 'model']]
    job.require(all(job.sha(path.read_bytes()) == data[name] for path, name in
        zip(paths, ['source_model_sha256', 'model_sha256'])), 'Keep both authentic inheritance model identities')
    before, after = [ET.fromstring(path.read_bytes()) for path in paths]
    job.require(after.attrib['name'] == 'cpp_sample_progress_8_2_0'
        and after.attrib['teaql_rs_version'] == '8.2.0' and after.attrib['teaql_rs_generated_symbols'] == 'true',
        'Use the exact current model configuration')
    for name in ['name', 'teaql_rs_version', 'teaql_rs_generated_symbols']:
        before.attrib.pop(name, None)
        after.attrib.pop(name, None)
    def shape(element):
        return [element.tag, element.attrib, [shape(child) for child in element]]
    job.require(shape(before) == shape(after), 'Preserve all inherited fields, parent links and privacy configuration')
    return raw, expected


def compiler_inputs(oracle):
    job = load_worker()
    job.require(oracle['maintenance_sqlite_observer'] is True and oracle['maintenance_log_observer'] is True
        and oracle['worker_sha256'] == WORKER_SHA256, 'Require the exact explicit original logger observer capability')
    artifacts = oracle['maintainer_probe']['artifacts']
    job.require(type(artifacts) is dict and len(artifacts) == 7
        and all(type(path) is str and re.fullmatch('[0-9a-f]{64}', checksum)
                for path, checksum in artifacts.items()), 'Bind all seven original Cargo artifact identities')
    aliases = {'domain', 'teaql_core', 'serde_json', 'teaql_runtime', 'teaql_provider_sqlite', 'rusqlite', 'log'}
    for label in ['observer_compile', 'configuration_observer_compile', 'scalar_observer_compile',
                  'native_metadata_observer_compile', 'maintainer_probe_compile']:
        steps = [step for step in oracle['steps'] if step['label'] == label]
        job.require(len(steps) == 1 and steps[0]['exit_code'] == 0, 'Require successful terminal observer compilation')
        command = steps[0]['command']
        selected = [command[index + 1].split('=', 1) for index, value in enumerate(command) if value == '--extern']
        job.require(len(selected) == 7 and {name for name, path in selected} == aliases
            and {path for name, path in selected} == set(artifacts), 'Use the same complete original dependency set in every phase')


def snapshot(value):
    job = load_worker()
    job.require(type(value) is dict and set(value) == TABLES and value['autocommit'] is True,
                'Keep all physical inherited tables, IDs and transaction cleanup')
    job.require(all(entry is None or (type(entry) is list and all(type(row) is dict for row in entry))
        for name, entry in value.items() if name != 'autocommit'), 'Preserve missing/empty tables and physical NULL')


def observation_values(values, raw, cases):
    job = load_worker()
    job.require(type(values) is dict and set(values) == {'input', 'cases'}
        and values['input'] == raw.decode() and type(values['cases']) is list
        and len(values['cases']) == len(cases) == 132, 'Keep complete exact current inputs and outcomes')
    for observed, case in zip(values['cases'], cases):
        value = observed['value']
        job.require(set(observed) == {'id', 'value'} and observed['id'] == case['id']
            and set(value) == {'outcome', 'records'} and type(value['records']) is list,
            'Keep every full sample outcome and original sample log sequence')
        outcome = value['outcome']
        job.require(type(outcome) is dict and 'schema_error' in outcome, 'Retain the real schema disposition')
        if outcome['schema_error'] is not None:
            job.require(set(outcome) == {'schema_error'} and type(outcome['schema_error']) is str,
                        'Do not claim sample execution after an original schema failure')
        else:
            job.require(set(outcome) == {'schema_error', 'rounds'}
                and len(outcome['rounds']) == case['input']['rounds'], 'Preserve all generated sample rounds')
            for round_value in outcome['rounds']:
                job.require(set(round_value) == {'before', 'after', 'report', 'logs'},
                            'Keep every physical/report/error/SQL outcome')
                snapshot(round_value['before'])
                snapshot(round_value['after'])
                report = round_value['report']
                job.require((set(report) == {'error'} and type(report['error']) is str and bool(report['error']))
                    or (set(report) == {'error', 'generated', 'skipped'} and report['error'] is None
                        and type(report['generated']) is dict and type(report['skipped']) is list),
                    'Preserve actual successful reports, skips and stop-on-error outcomes')
                job.require(type(round_value['logs']) is list, 'Retain ordered original SQL entries')
                for entry in round_value['logs']:
                    job.require(set(entry) == LOG_FIELDS and type(entry['params']) is list,
                                'Keep all non-clock SQL fields and both outer trace vectors')
        if not case['input'].get('enabled', False):
            job.require(value['records'] == [], 'Disabled/missing sample Info capture emits no messages')
        for record in value['records']:
            job.require(set(record) == {'level', 'target', 'message'}
                and record['level'] == 'INFO' and record['target'] == TARGET
                and type(record['message']) is str and bool(record['message']),
                'Retain exact original Info level, module target and complete message text')
    return values


def raw_observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    original = ORIGINAL.read_bytes()
    job.require(job.sha(original) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(original)), 'Keep the full fresh original compiler/runtime record unchanged')
    compiler_inputs(oracle)
    raw, cases = fixtures()
    return observation_values(values, raw, cases)


def observations(oracle, reference, source):
    result = copy.deepcopy(raw_observations(oracle, reference, source))
    for case in result['cases']:
        records = case['value'].pop('records')
        case['value']['messages'] = [record['message'] for record in records]
    return result
