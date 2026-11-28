"""Bind complete current typed lookup observations and inherited source refusal."""
import collections
import copy
import gzip
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_business_id_lookups_configured_original_worker.json'
ORIGINAL_SHA256 = '29480ab5f0c4acd98e15e8ab24e86de6ddef67fcfc46ab5642988e159951118b'
REFUSAL = BASE / 'm6_business_id_inherited_lookup_original_worker.json'
REFUSAL_SHA256 = '4ba1223431a9e6e74b96dc1f2aed99395c6d60fed1e48da52218681dad10746f'
CORPUS = ROOT / 'tests/parity/business_id_lookups_corpus_8_2_0.json'
CORPUS_SHA256 = 'a5e6f79c45297e433646bbb4c0250ab7e504e45fbe28d01f3ea7c169019b9d49'
SQL = ROOT / 'tests/support/business_id_lookup_rows.sql'
SQL_SHA256 = 'cf7ada15a8674bb6b6076cd9b716f8a38f38021dcda2bce1047eee69869cbd49'
INHERITED_MODEL = ROOT / 'tests/migration_8_2_0/models/business_id_inherited.xml'
INHERITED_MODEL_SHA256 = '2a3907707b055499b3ff0328d4e6d994407a2ef58a7f1af46eaffc4e61be9563'
LOG_FIELDS = {'sql', 'params', 'operation', 'comment', 'purpose', 'audit_reason',
    'debug_sql', 'pretty_sql', 'context', 'trace', 'trace_chain', 'result_count',
    'result_type', 'affected_rows', 'summary'}
NATIVE_COUNT_FRAMES = {
    f'TraceNode {{ kind: Comment, entity_type: "{entity}", entity_id: None, comment: "execute_for_count()" }}':
    f'TraceNode {{ kind: Comment, entity_type: "{entity}", entity_id: None, comment: "executeForCount()" }}'
    for entity in ['Receipt', 'Ticket']}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def inputs():
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256 and job.sha(SQL.read_bytes()) == SQL_SHA256,
                'Preserve every complete lookup input and its SQLite rows')
    corpus = job.strict_json(raw)
    path = ROOT / 'tests/parity/business_id_lookups_5_0_6_cases.json.gz'
    job.require(corpus['schema'] == 'teaql.cpp.business_id_lookup_cases.v1'
        and job.sha(path.read_bytes()) == corpus['historical_inputs_sha256'][str(path.relative_to(ROOT))],
        'Bind the immutable historical inputs without reusing historical expected values')
    historical = job.strict_json(gzip.decompress(path.read_bytes()))
    job.require(canonical(corpus['cases']) == canonical([
        dict(id=f'lookup_{index:04d}', input=row['input'])
        for index, row in enumerate(historical['cases'])])
        and collections.Counter(row['input']['entity'] for row in corpus['cases'])
            == {'receipt': 240, 'ticket': 240, 'document': 48},
        'Preserve all 528 ordered ordinary/inherited lookup inputs')
    return raw, corpus['cases']


def observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete compiler receipts and exact original observer bytes')
    result = validate_binding(oracle, reference, source)['observation']
    raw = ORIGINAL.read_bytes()
    job.require(job.sha(raw) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(raw)),
        'Keep every complete fresh original lookup observation')
    corpus, cases = inputs()
    selected = [row for row in cases if row['input']['entity'] != 'document']
    job.require(type(result) is dict and set(result) == {'input', 'scope', 'cases'}
        and result['input'] == corpus.decode() and result['scope'] == 'ordinary'
        and type(result['cases']) is list
        and [row['id'] for row in result['cases']] == [row['id'] for row in selected],
        'Require all 480 ordered complete ordinary lookup outcomes')
    for row in result['cases']:
        value = row['value']
        job.require(type(row) is dict and set(row) == {'id', 'value'} and type(value) is dict,
                    'Retain each complete identified typed lookup')
        if set(value) == {'error'}:
            job.require(type(value['error']) is str and bool(value['error']),
                        'Keep actual typed-constructor refusals')
            continue
        job.require(set(value) == {'manual', 'lookup', 'after', 'manual_state', 'lookup_state',
            'after_state', 'value', 'rows', 'scalar', 'error', 'logs'}, 'Keep every query and execution field')
        for phase in ['manual_state', 'lookup_state', 'after_state']:
            job.require(type(value[phase]) is dict
                and set(value[phase]) == {'core', 'options', 'selection', 'converted'}
                and all(type(text) is str for text in value[phase].values()),
                'Keep complete public Core/options/selection/consuming states')
        for entry in value['logs']:
            job.require(type(entry) is dict and set(entry) == LOG_FIELDS
                and type(entry['trace']) is list and type(entry['trace_chain']) is list,
                'Retain all fifteen SQL fields and both complete trace vectors')
    return result


def compare(actual, expected):
    load_worker().require(canonical(actual) == canonical(expected),
        'Keep complete typed lookup states, loaded rows, errors, SQL and JSON scalar types exact')


def cpp_observations(oracle, reference, source):
    result = copy.deepcopy(observations(oracle, reference, source))
    _, cases = inputs()
    selected = {row['id']: row['input'] for row in cases}
    adapted = 0
    for row in result['cases']:
        if selected[row['id']]['mode'] != 'count':
            continue
        for log in row['value'].get('logs', []):
            for index, frame in enumerate(log['trace_chain']):
                if frame in NATIVE_COUNT_FRAMES:
                    log['trace_chain'][index] = NATIVE_COUNT_FRAMES[frame]
                    adapted += 1
    load_worker().require(adapted == 72,
        'Adapt only the actual count operation frames to the agreed native method spelling')
    return result


def inherited_refusal(record):
    job = load_worker()
    raw = REFUSAL.read_bytes()
    job.require(type(record) is dict and job.sha(raw) == REFUSAL_SHA256
        and canonical(record) == canonical(job.strict_json(raw)),
        'Preserve the complete unchanged original inherited compiler refusal')
    job.require(job.sha(INHERITED_MODEL.read_bytes()) == INHERITED_MODEL_SHA256
        and record['model_sha256'] == INHERITED_MODEL_SHA256
        and record['schema'] == job.NATIVE_CAPABILITIES and record['complete'] is True
        and record['outcome'] == 'compiler_refusal'
        and record['owned_directory_removed'] is True and record['publication_directory_removed'] is True
        and record['original_sources_before'] == record['original_sources_after']
        and record['references_before'] == record['references_after']
        and 'cpp_sources' not in record and 'maintainer_probe' not in record,
        'A whole-crate original source refusal cannot become execution or SDK publication evidence')
    steps = [step for step in record['steps'] if step['label'] == 'original_compile']
    job.require(len(steps) == 1 and steps[0]['exit_code'] == 101,
                'Require the actual original Rust compiler refusal stage')
    errors = job.compiler_errors(steps[0]['stdout'], record['original_package_id'])
    job.require(canonical(errors) == canonical(record['compiler_errors'])
        and len(errors) == 20
        and collections.Counter(error['code'] for error in errors) == {'E0425': 16, 'E0433': 4},
        'Keep all twenty inherited type/BusinessIdSlot compiler errors')
    _, cases = inputs()
    return dict(stage='original_compiler_refusal', errors=errors,
        unavailable_execution_inputs=[row['id'] for row in cases if row['input']['entity'] == 'document'],
        original_sdk_adapted=False, cpp_sdk_published=False, whole_goal_complete=False)
