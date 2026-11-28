"""Bind all current scalar candidate branches and the actual-bool source refusal."""
import collections
import contextlib
import gzip
import json
import sqlite3
import xml.etree.ElementTree as ET

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_generated_scalar_candidates_projected_original_worker.json'
ORIGINAL_SHA256 = 'cd6449ae58d82b57da97fdb295cc6bc522919062a2658432d63d96be424e01e1'
REFUSAL = BASE / 'm6_generated_scalar_bool_original_worker.json'
REFUSAL_SHA256 = 'f6cd1b7e940d0a00cda7da75cd46b9491a9c460fd4c3fb1117bb4a85e4c0d491'
CORPUS = ROOT / 'tests/parity/generated_scalar_candidates_corpus_8_2_0.json'
CORPUS_SHA256 = '894d8013c9e8f3a7c69e6a2ec56ada7beda7d9ce99c586022484dfb6b79eef39'
KINDS = ['text', 'integer', 'nullable_integer', 'number', 'double', 'date', 'timestamp', 'boolean']
COUNTS = dict(zip(KINDS, [52, 52, 52, 44, 44, 44, 44, 44]))
DEFAULTS = dict(text='red', integer=1, nullable_integer=1, number=1.5, double=1.5,
                date='2026-10-01', timestamp=1790812800000, boolean='true')


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def fixtures():
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Keep complete current scalar inputs and SQL exact')
    data = job.strict_json(raw)
    job.require(data['schema'] == 'teaql.cpp.generated_scalar_candidates_cases.v1'
        and data['historical_expected_results_used'] is False
        and [g['kind'] for g in data['groups']] == KINDS, 'Require all eight declared scalar branches')
    model = ET.fromstring((ROOT / 'tests/migration_8_2_0/models/generated_scalar_candidates.xml').read_bytes())
    document = model.find('document')
    expected = []
    for group in data['groups']:
        kind = group['kind']
        source_model = ROOT / group['source_model']
        source_input = ROOT / group['historical_input_artifact']
        job.require(job.sha(source_model.read_bytes()) == group['source_model_sha256']
            and job.sha(source_input.read_bytes()) == group['historical_input_sha256']
            and group['field'] == 'choice_' + kind,
            'Keep each historical scalar model/input and its explicit destination field')
        old_model = ET.fromstring(source_model.read_bytes())
        job.require(document.attrib[group['field']] == old_model.find('record').attrib['choice'],
                    'Preserve authentic type/candidate declarations')
        prior = job.strict_json(gzip.decompress(source_input.read_bytes()))
        job.require(prior['case'] == kind and len(prior['cases']) == COUNTS[kind]
            and job.sha(prior['sql'].encode()) == group['historical_sql_sha256'],
            'Keep every original branch and SQL stimulus')
        expected.extend(dict(id=f'{kind}/{index:03d}', kind=kind, input=row['input'])
                        for index, row in enumerate(prior['cases']))
        with contextlib.closing(sqlite3.connect(':memory:')) as old, \
             contextlib.closing(sqlite3.connect(':memory:')) as current:
            old.executescript(prior['sql'])
            current.executescript(group['sql'])
            source_rows = old.execute('SELECT id,platform,name,choice,version FROM record_data ORDER BY id').fetchall()
            expected_rows = [[identity, tenant, name,
                *[value if key == kind else DEFAULTS[key] for key in KINDS], version]
                for identity, tenant, name, value, version in source_rows]
            observed = [list(row) for row in current.execute('SELECT * FROM document_data ORDER BY id')]
            job.require(canonical(expected_rows) == canonical(observed)
                and current.execute('SELECT id,name,version FROM tenant_data').fetchall() == [(1, 'Tenant', 1)]
                and set(row[0] for row in current.execute("SELECT name FROM sqlite_master WHERE type='table'"))
                    == {'tenant_data', 'document_data'},
                'Preserve every source target value and explicit companion scalar fixture')
    job.require(len(data['cases']) == 376 and canonical(data['cases']) == canonical(expected)
        and collections.Counter(row['kind'] for row in data['cases']) == COUNTS,
        'Preserve every ordered historical scalar candidate input without old expected results')
    return raw, data['cases']


def reference_refusal(record):
    job = load_worker()
    original = REFUSAL.read_bytes()
    job.require(type(record) is dict and job.sha(original) == REFUSAL_SHA256
        and canonical(record) == canonical(job.strict_json(original)),
        'Preserve the entire fresh actual-bool compiler refusal')
    job.require(record['schema'] == job.NATIVE_CAPABILITIES and record['complete'] is True
        and record['outcome'] == 'compiler_refusal' and record['owned_directory_removed'] is True
        and record['publication_directory_removed'] is True
        and record['references_before'] == record['references_after']
        and record['original_sources_before'] == record['original_sources_after']
        and bool(record['original_sources_before']) and 'cpp_sources' not in record,
        'A compiler refusal is not a generated or runtime oracle')
    model = ROOT / 'tests/migration_8_2_0/models/generated_scalar_bool_candidates.xml'
    job.require(job.sha(model.read_bytes()) == record['model_sha256']
        and ET.fromstring(model.read_bytes()).find('record').attrib['choice']
            == 'bool(candidates=true,false)', 'Keep the actual-bool model bound to its refusal')
    errors = record['compiler_errors']
    job.require(len(errors) == 4 and all(row['code'] == 'E0599' for row in errors)
        and collections.Counter(row['message'] for row in errors) == {
            'no method named `with_choice_is` found for struct `record::request::RecordRequest<R>` in the current scope': 2,
            'no method named `with_choice_is_not` found for struct `record::request::RecordRequest<R>` in the current scope': 2},
        'Retain the exact source boolean-candidate failure, not an unrelated tool failure')
    steps = [row for row in record['steps'] if row['label'] == 'original_compile']
    job.require(len(steps) == 1 and steps[0]['exit_code'] == 101,
                'Require terminal actual original compiler rejection')
    return errors


def observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete original scalar compiler records and exact source bytes')
    values = validate_binding(oracle, reference, source)['observation']
    raw = ORIGINAL.read_bytes()
    job.require(job.sha(raw) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(raw)),
        'Keep every complete original scalar/temporal observation')
    corpus, cases = fixtures()
    job.require(type(values) is dict and set(values) == {'input', 'cases'}
        and values['input'] == corpus.decode() and type(values['cases']) is list
        and len(values['cases']) == len(cases), 'Keep exact full scalar input/output')
    for row, case in zip(values['cases'], cases):
        job.require(type(row) is dict and set(row) == {'id', 'value'} and row['id'] == case['id']
            and type(row['value']) is dict and set(row['value']) == {'filter', 'rows', 'error', 'logs'},
            'Keep every tree, decoded value, error and SQL diagnostic')
        for value in row['value']['rows']:
            job.require(set(value) == {'id','version','json','targetLoaded','targetValue'}
                and type(value['targetLoaded']) is bool
                and (value['targetLoaded'] or value['targetValue'] is None),
                'Retain explicit target loading and actual selected values')
    reference_refusal(job.strict_json(REFUSAL.read_bytes()))
    return values
