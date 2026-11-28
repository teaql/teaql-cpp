"""Bind complete current generated pagination/count/hint execution evidence."""
import collections
import copy
import gzip
import json

from build_request_execution_corpus import make_corpus
from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_request_execution_original_worker.json'
ORIGINAL_SHA256 = 'cb44afb4efefe241d713b1ce1de23bc6e2c38705d5b4c30a02cbb73ff1471cab'
CORPUS = ROOT / 'tests/parity/request_execution_corpus_8_2_0.json'
CORPUS_SHA256 = 'd386695bdfce6eae19658b46ef3fae6914a038bd20940452fe0530aa620f0df5'
LOG_FIELDS = {'sql', 'params', 'operation', 'comment', 'purpose', 'audit_reason',
    'debug_sql', 'pretty_sql', 'context', 'trace', 'trace_chain', 'result_count',
    'result_type', 'affected_rows', 'summary'}
NATIVE_FRAMES = {}
for _entity in ['Person', 'Product', 'Order', 'Line']:
    for _rust, _cpp, _count in [('execute_for_count()', 'executeForCount()', 352),
            ('count_as(\\"business_total\\")', 'countAs(\\"business_total\\")', 80)]:
        _prefix = f'TraceNode {{ kind: Comment, entity_type: "{_entity}", entity_id: None, comment: "'
        NATIVE_FRAMES[_prefix + _rust + '" }'] = (_prefix + _cpp + '" }', _count)


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def inputs():
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Bind the complete execution corpus')
    corpus = job.strict_json(raw)
    job.require(canonical(corpus) == canonical(make_corpus()),
                'Retain all historical inputs and the complete declared hint matrix')
    return raw, corpus['cases']


def observations(oracle, reference, source):
    job = load_worker()
    result = validate_binding(oracle, reference, source)['observation']
    raw = ORIGINAL.read_bytes()
    job.require(job.sha(raw) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(raw)),
        'Preserve complete fresh original execution evidence')
    corpus, cases = inputs()
    job.require(type(result) is dict and set(result) == {'input', 'cases'}
        and result['input'] == corpus.decode()
        and [(row['id'], row['family']) for row in result['cases']]
            == [(row['id'], row['family']) for row in cases],
        'Require every ordered execution input and its declared family')
    for row, case in zip(result['cases'], cases):
        value = row['value']
        job.require(set(row) == {'id', 'family', 'value'} and type(value) is dict
            and set(value) == {'runs', 'logs'}
            and len(value['runs']) == case['input'].get('rounds', 1),
            'Preserve all complete actual executions, not just successful rows')
        for run in value['runs']:
            job.require(type(run) is dict and set(run) == {'value', 'total_count', 'aggregations', 'error'},
                'Keep values, exact totals, statistical values and errors')
        for log in value['logs']:
            job.require(type(log) is dict and set(log) == LOG_FIELDS
                and type(log['trace']) is list and type(log['trace_chain']) is list,
                'Keep all fifteen SQL fields and both complete trace vectors')
    job.require(sum(len(row['value']['runs']) for row in result['cases']) == 10368
        and sum(len(row['value']['logs']) for row in result['cases']) == 11968,
        'Require all observed execution and SQL records')
    return result


def cpp_observations(oracle, reference, source):
    job = load_worker()
    result = copy.deepcopy(observations(oracle, reference, source))
    adapted = collections.Counter()
    for row in result['cases']:
        for log in row['value']['logs']:
            for index, frame in enumerate(log['trace_chain']):
                if frame in NATIVE_FRAMES:
                    log['trace_chain'][index] = NATIVE_FRAMES[frame][0]
                    adapted[frame] += 1
    job.require(dict(adapted) == {frame: value[1] for frame, value in NATIVE_FRAMES.items()},
        'Adapt only checked complete frames for the agreed native count method spelling')
    return result


def compare(actual, expected):
    load_worker().require(canonical(actual) == canonical(expected),
        'Keep complete generated execution values, errors, totals, SQL and JSON types exact')
