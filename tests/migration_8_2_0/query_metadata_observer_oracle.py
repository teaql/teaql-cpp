"""Bind complete trusted metadata callbacks and validate physical query clocks."""
import copy
import re

from build_query_metadata_observer_corpus import make_corpus
from generated_query_oracle import validate_binding
from request_execution_oracle import LOG_FIELDS, canonical
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_query_metadata_observer_root_original_worker.json'
ORIGINAL_SHA256 = '7860adae3596d2e864e399161e3ea8bcd101ecda9a58791a89bbcfdea7480922'
CORPUS = ROOT / 'tests/parity/query_metadata_observer_corpus_8_2_0.json'
CORPUS_SHA256 = 'a3c4a04f14e25de49fb5c7830eeeb6f63b2dd7728b76fd3c93f53c6e4f6bd6ab'
VALUE_FIELDS = {'rows', 'count', 'error', 'events', 'logs'}
EVENT_FIELDS = {'callback', 'metadata', 'started_nanos', 'ended_nanos'}
RUST_FRAME = ('TraceNode { kind: Comment, entity_type: "School", entity_id: None, '
              'comment: "execute_for_count()" }')
CPP_FRAME = RUST_FRAME.replace('execute_for_count()', 'executeForCount()')
CLOCK_PAIR = re.compile(
    r'started_at: SystemTime \{ tv_sec: (0|[1-9][0-9]*), tv_nsec: (0|[1-9][0-9]*) \}, '
    r'ended_at: SystemTime \{ tv_sec: (0|[1-9][0-9]*), tv_nsec: (0|[1-9][0-9]*) \}')


def inputs():
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256
        and canonical(job.strict_json(raw)) == canonical(make_corpus()),
        'Keep all 144 declared metadata observer inputs')
    return raw, job.strict_json(raw)['cases']


def quoted_end(text, offset):
    """Skip one Debug string without interpreting its contents as structure."""
    index = offset + 1
    while index < len(text):
        if text[index] == '\\':
            index += 2
        elif text[index] == '"':
            return index + 1
        else:
            index += 1
    raise ValueError('Require a complete quoted Debug string')


def native_metadata(text):
    result, count, index = [], 0, 0
    while index < len(text):
        if text[index] == '"':
            end = quoted_end(text, index)
            result.append(text[index:end])
            index = end
        elif text.startswith(RUST_FRAME, index):
            result.append(CPP_FRAME)
            index += len(RUST_FRAME)
            count += 1
        else:
            result.append(text[index])
            index += 1
    return ''.join(result), count


def project_event(event):
    """Validate the single actual statement clock; retain every other Debug byte."""
    job = load_worker()
    job.require(type(event) is dict and set(event) == EVENT_FIELDS
        and event['callback'] in ['first', 'second'] and type(event['metadata']) is str,
        'Retain complete callback identity, metadata and raw clocks')
    text = event['metadata']
    job.require(text.startswith('ExecutionMetadata { statements: [], sql_log: ')
        and text.endswith(' }'), 'Require this corpus\'s complete single-statement metadata')
    result, pairs, index = [], [], 0
    while index < len(text):
        if text[index] == '"':
            end = quoted_end(text, index)
            result.append(text[index:end])
            index = end
            continue
        match = CLOCK_PAIR.match(text, index)
        if match:
            start_sec, start_ns, end_sec, end_ns = map(int, match.groups())
            start, end = start_sec * 10**9 + start_ns, end_sec * 10**9 + end_ns
            job.require(start_ns < 10**9 and end_ns < 10**9 and 0 <= start <= end < 2**64
                and ((start == end == 0) or (start > 0 and end > 0)),
                'Require valid ordered execution instants or the unchanged unrecorded epoch')
            pairs.append((start, end))
            result.append(match.group() if start == 0 else
                'started_at: <validated recorded clock>, ended_at: <validated recorded clock>')
            index = match.end()
            continue
        job.require(not text.startswith(('started_at:', 'ended_at:'), index),
                    'Reject malformed or incomplete structural clock fields')
        result.append(text[index])
        index += 1
    job.require(len(pairs) == 1 and type(event['started_nanos']) is int
        and type(event['ended_nanos']) is int
        and pairs[0] == (event['started_nanos'], event['ended_nanos']),
        'Bind both raw JSON instants to the complete root metadata clock')
    return dict(event, metadata=''.join(result),
        started_nanos=0 if pairs[0][0] == 0 else '<validated recorded clock>',
        ended_nanos=0 if pairs[0][1] == 0 else '<validated recorded clock>')


def comparison(values):
    job = load_worker()
    raw, cases = inputs()
    job.require(type(values) is dict and set(values) == {'input', 'cases'}
        and values['input'] == raw.decode() and type(values['cases']) is list
        and [row['id'] for row in values['cases']] == [case['id'] for case in cases],
        'Preserve the exact ordered input set and every complete result')
    result = copy.deepcopy(values)
    for row in result['cases']:
        job.require(type(row) is dict and set(row) == {'id', 'value'}
            and type(row['value']) is dict and set(row['value']) == VALUE_FIELDS,
            'Keep all values, errors, callbacks and operator logs')
        value = row['value']
        job.require(type(value['rows']) is list and type(value['events']) is list
            and type(value['logs']) is list
            and (value['count'] is None or type(value['count']) is int)
            and (value['error'] is None or type(value['error']) is str),
            'Preserve native JSON scalar and collection types')
        for entity in value['rows']:
            job.require(type(entity) is list and len(entity) == 2
                and all(type(number) is int and number >= 0 for number in entity),
                'Preserve exact entity identities and optimistic versions')
        for log in value['logs']:
            job.require(type(log) is dict and set(log) == LOG_FIELDS,
                        'Retain all fifteen safe SQL fields')
        value['events'] = [project_event(event) for event in value['events']]
    return result


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    raw = ORIGINAL.read_bytes()
    job.require(job.sha(raw) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(raw)),
        'Bind the complete fresh current original and its actual compiled probe')
    comparison(values)
    job.require(len(values['cases']) == 144
        and sum(len(row['value']['events']) for row in values['cases']) == 64
        and sum(len(row['value']['logs']) for row in values['cases']) == 72,
        'Retain all 144 original cases, 64 callbacks and 72 safe SQL records')
    return values


def adapt(values):
    job = load_worker()
    result = copy.deepcopy(values)
    metadata_frames = log_frames = 0
    for row in result['cases']:
        for event in row['value']['events']:
            event['metadata'], count = native_metadata(event['metadata'])
            metadata_frames += count
        for log in row['value']['logs']:
            for index, frame in enumerate(log['trace_chain']):
                if frame == RUST_FRAME:
                    log['trace_chain'][index] = CPP_FRAME
                    log_frames += 1
    job.require(metadata_frames == 12 and log_frames == 18,
        'Adapt only the exact twelve metadata and eighteen log native count frames')
    return result


def cpp_observations(oracle, reference, source):
    return adapt(observations(oracle, reference, source))


def compare(actual, expected):
    load_worker().require(canonical(comparison(actual)) == canonical(comparison(expected)),
        'Keep every callback, outcome, binding, metadata field and safe log exact after clock validation')
