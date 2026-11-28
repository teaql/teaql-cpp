"""Bind the authentic current application-owned sample-hook inputs."""
import copy
import gzip
import json
import xml.etree.ElementTree as ET

from generated_query_oracle import validate_binding
from generated_sample_progress_oracle import compiler_inputs
from generated_sample_types_oracle import LOG_FIELDS
from run_generator_compiler import ROOT, BASE, load_worker

CORPUS = ROOT / 'tests/parity/custom_sample_corpus_8_2_0.json'
CORPUS_SHA256 = 'ddc87447e61bca5b540862a781bac7ae61f4f81359014fdbf07fec3534ed649d'
CANONICAL_SHA256 = '06decb1746a8add382bad7cc74679df1de9c5e12807044efa96da6cb7ebb4d9b'
SOURCE_MODEL = 'tests/generator/candidates.xml'
SOURCE_MODEL_SHA256 = '5e506dd4bbaab7274f4f0edeb99a9e857815a5713639b18efef6593f4a63288f'
MODEL = 'tests/migration_8_2_0/models/generated_custom_sample.xml'
MODEL_SHA256 = '86fa306214c5eccd01d864edf61f6683f536f6ad42c29d8b6a716c92955e552a'
ARCHIVE_SHA256 = {
    'full': '5d86b3a4a166ce9c618b32d372491b3bef4d35f3d8d9642910564f7a5e601e25',
    'focused': 'ef42329daacb6730b9e7e52e3785d886b25c01b4543c629abf306d65f1088b3f',
}
INDEX = BASE / 'm6_custom_sample_original_observation_index.json'
INDEX_SHA256 = 'ffac09a3c088399275aba1d8ea8e3d18356eacaafbd60745e582e91007bf5c6b'
TABLES = {'platform', 'order_status', 'person', 'record', 'ids', 'autocommit'}
INFO_TARGET = 'cpp_custom_sample_8_2_0_core::sample_data'


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def corpus_values(data):
    job = load_worker()
    job.require(job.sha(canonical(data).encode()) == CANONICAL_SHA256,
                'Admit only the complete fixed current semantic stimulus')
    for name, checksum in [(SOURCE_MODEL, SOURCE_MODEL_SHA256), (MODEL, MODEL_SHA256)]:
        path = ROOT / name
        job.require(path.is_file() and not path.is_symlink() and job.sha(path.read_bytes()) == checksum,
                    'Preserve both complete authentic custom sample models')
    before, after = [ET.fromstring((ROOT / name).read_bytes()) for name in [SOURCE_MODEL, MODEL]]
    job.require(after.attrib['name'] == 'cpp_custom_sample_8_2_0'
        and after.attrib['teaql_rs_version'] == '8.2.0'
        and after.attrib['teaql_rs_generated_symbols'] == 'true', 'Use the exact current model settings')
    for name in ['name', 'teaql_rs_version', 'teaql_rs_generated_symbols']:
        before.attrib.pop(name, None)
        after.attrib.pop(name, None)

    def shape(element):
        return [element.tag, element.attrib, [shape(child) for child in element]]

    job.require(shape(before) == shape(after), 'Keep every original entity, field, recipe and constant')
    groups, cases, full = [], [], None
    for family, filename, count, calls in [
        ('full', 'custom_sample_5_0_6_cases.json.gz', 140, 176),
        ('focused', 'custom_sample_5_0_6_focused_cases.json.gz', 23, 32),
    ]:
        path = ROOT / 'tests/parity' / filename
        job.require(path.is_file() and not path.is_symlink(), 'Require the authentic input archive')
        raw = path.read_bytes()
        job.require(job.sha(raw) == ARCHIVE_SHA256[family], 'Keep the exact historical input archive')
        archived = job.strict_json(gzip.decompress(raw))
        rows = archived['cases']
        job.require(len(rows) == count and sum(row['input']['rounds'] for row in rows) == calls,
                    'Keep all original ordered sample invocations')
        group = dict(family=family, historical_input_artifact=str(path.relative_to(ROOT)),
                     historical_input_sha256=job.sha(raw), inputs=count, calls=calls)
        if family == 'full':
            full = rows
            indices = list(range(count))
        else:
            indices = archived['indices']
            job.require(type(indices) is list and len(indices) == count
                and all(type(index) is int and 0 <= index < 140 for index in indices)
                and all(row['input'] == full[index]['input'] for row, index in zip(rows, indices)),
                'Bind every focused input to its actual full-corpus index')
            group['indices'] = indices
        groups.append(group)
        cases.extend(dict(id=f'{family}/{index:03d}', family=family,
                          historical_index=historical_index, input=row['input'])
                     for index, (row, historical_index) in enumerate(zip(rows, indices)))
    expected = dict(schema='teaql.cpp.custom_sample_cases.v1', historical_expected_results_used=False,
                    source_model=SOURCE_MODEL, source_model_sha256=SOURCE_MODEL_SHA256,
                    model=MODEL, model_sha256=MODEL_SHA256, groups=groups, cases=cases)
    job.require(canonical(data) == canonical(expected),
                'Keep all 163 ordered custom inputs and 208 calls without historical expected outputs')
    return cases


def fixtures():
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(not CORPUS.is_symlink() and job.sha(raw) == CORPUS_SHA256,
                'Keep the exact complete current custom sample stimulus manifest')
    return raw, corpus_values(job.strict_json(raw))


def original_index():
    job = load_worker()
    raw = INDEX.read_bytes()
    job.require(not INDEX.is_symlink() and job.sha(raw) == INDEX_SHA256,
                'Keep the exact compact index of both actual original process outcomes')
    return job.strict_json(raw)['families']


def physical(value):
    job = load_worker()
    job.require(type(value) is dict and set(value) == TABLES and value['autocommit'] is True,
                'Keep all modeled/root/ID-space tables and transaction cleanup')
    job.require(all(rows is None or (type(rows) is list and all(type(row) is dict for row in rows))
        for name, rows in value.items() if name != 'autocommit'),
        'Preserve every physical row, NULL, empty and absent table')


def observation_values(values, raw, cases):
    job = load_worker()
    family = values['family']
    indexed = original_index()
    job.require(type(values) is dict and set(values) == {'input', 'family', 'cases'}
        and family in indexed and values['input'] == raw.decode(),
        'Bind complete actual observations to the exact current ordered stimulus')
    selected = [case for case in cases if case['family'] == family]
    expected = indexed[family]
    job.require(type(values['cases']) is list and len(values['cases']) == len(selected) == expected['inputs'],
                'Keep every full/focused process case')
    for observed, case in zip(values['cases'], selected):
        job.require(type(observed) is dict and set(observed) == {'id', 'value'}
            and observed['id'] == case['id']
            and job.sha(canonical(observed).encode()) == expected['cases_sha256'][case['id']],
            'Keep the complete current original outcome and every JSON scalar type exact')
        value = observed['value']
        job.require(set(value) == {'schema_error', 'schema_before', 'schema_stored', 'prepared', 'rounds', 'after_close'}
            and value['schema_error'] is None and len(value['rounds']) == case['input']['rounds'],
            'Retain authentic schema/setup, every call and post-close state')
        for name in ['schema_before', 'schema_stored', 'prepared', 'after_close']:
            physical(value[name])
        for entry in value['rounds']:
            job.require(set(entry) == {'calls', 'messages', 'source_records', 'before', 'report', 'after', 'logs', 'plans', 'audits'},
                        'Preserve all hooks, immutable plans, safe audits, reports and SQL')
            physical(entry['before'])
            physical(entry['after'])
            job.require(all(type(record) is dict and set(record) == LOG_FIELDS for record in entry['logs']),
                        'Retain every non-clock SQL field and both trace vectors')
            records = entry['source_records']
            job.require(type(records) is list
                and all(type(record) is dict and set(record) == {'level', 'target', 'message'}
                    and record['level'] == 'INFO' and record['target'] == INFO_TARGET
                    and type(record['message']) is str for record in records)
                and entry['messages'] == [record['message'] for record in records]
                and (case['input']['enabled'] or not records),
                'Retain the actual original Info facade source, ordering, messages and enabled state')
        job.require(canonical(value['after_close']) == canonical(value['rounds'][-1]['after']),
                    'Context close cannot silently mutate physical storage')
    return values


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    indexed = original_index()
    family = values['family']
    job.require(family in indexed, 'Require a complete actual original custom sample process')
    expected = indexed[family]
    path = BASE / f'm6_custom_sample_{family}_original_worker.json'
    job.require(not path.is_symlink() and job.sha(path.read_bytes()) == expected['original_worker_sha256']
        and job.sha(canonical(oracle).encode()) == expected['original_worker_canonical_sha256']
        and oracle['model_sha256'] == expected['model_sha256'] == MODEL_SHA256
        and job.sha(source) == expected['source_sha256']
        and oracle['scalar_types'] == reference['scalar_types'],
        'Bind the exact current complete SDK, scalar facts, maintained observer and original process')
    compiler_inputs(oracle)
    raw, cases = fixtures()
    return observation_values(values, raw, cases)


def cpp_observations(oracle, reference, source):
    values = copy.deepcopy(observations(oracle, reference, source))
    # The native facade exposes Info messages; the unchanged original records
    # retain their real level/target outside this explicitly bounded projection.
    for case in values['cases']:
        for entry in case['value']['rounds']:
            del entry['source_records']
    return values
