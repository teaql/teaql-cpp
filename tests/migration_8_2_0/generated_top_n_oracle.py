"""Bind complete generated Top-N graphs, provider SQL and trusted metadata."""
import collections
import copy
import hashlib

from build_generated_top_n_corpus import make_corpus
from generated_query_oracle import validate_binding
from query_metadata_observer_oracle import CLOCK_PAIR, quoted_end
from request_execution_oracle import LOG_FIELDS, canonical
from request_execution_quoted_fk_oracle import SQL_INPUTS
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_generated_top_n_reusable_original_worker.json'
ORIGINAL_SHA256 = '72e2e7a31712ad1b706e78ee20c1db2bf043b5d6d51b6e6bac584f6aa9653c56'
CORPUS = ROOT / 'tests/parity/generated_top_n_corpus_8_2_0.json'
CORPUS_SHA256 = 'ed22074abc9809c2cc520cedb9da14d04d3d6854d782f9ab76962248f3478e4b'
VALUE_FIELDS = {'result', 'error', 'events', 'logs', 'physical_sql', 'source_unchanged'}
LIST_FIELDS = {'data', 'total_count', 'aggregations', 'summary', 'facets', 'loaded'}
PERSON_FIELDS = {'id', 'version', 'name', 'name_loaded', 'orders_state', 'orders'}
ORDER_FIELDS = {'id', 'version', 'priority', 'priority_loaded', 'seller', 'seller_loaded'}
EVENT_FIELDS = {'metadata', 'started_nanos', 'ended_nanos'}
NATIVE_FRAMES = {}
for _entity, _rust, _cpp, _count in [
    ('Person', 'select_orders_with', 'selectOrdersWith', 1216),
    ('Order', 'select_seller_with', 'selectSellerWith', 256),
]:
    _frame = ('TraceNode { kind: Comment, entity_type: "' + _entity
              + '", entity_id: None, comment: "' + _rust + '(...)" }')
    NATIVE_FRAMES[_frame] = (_frame.replace(_rust, _cpp), _count)


def require(value, message):
    if not value:
        raise ValueError(message)


def inputs():
    job = load_worker()
    raw = CORPUS.read_bytes()
    require(job.sha(raw) == CORPUS_SHA256
        and canonical(job.strict_json(raw)) == canonical(make_corpus()),
        'Retain every bounded Top-N input and its original bytes')
    for name, checksum in SQL_INPUTS.items():
        require(job.sha((ROOT / name).read_bytes()) == checksum,
                'Preserve the exact existing physical schema and data')
    return raw, job.strict_json(raw)['cases']


def project_event(event):
    """Validate a recorded statement clock without interpreting quoted values."""
    require(type(event) is dict and set(event) == EVENT_FIELDS
        and type(event['metadata']) is str, 'Retain complete raw metadata and root instants')
    text = event['metadata']
    require(text.startswith('ExecutionMetadata { statements: [], sql_log: ')
        and text.endswith(' }'), 'Require the actual single-statement metadata shape')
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
            require(start_ns < 10**9 and end_ns < 10**9 and 0 <= start <= end < 2**64
                and ((start == end == 0) or (start > 0 and end > 0)),
                'Require ordered valid instants or the unchanged unrecorded epoch')
            pairs.append((start, end))
            result.append(match.group() if start == 0 else
                'started_at: <validated recorded clock>, ended_at: <validated recorded clock>')
            index = match.end()
            continue
        require(not text.startswith(('started_at:', 'ended_at:'), index),
                'Reject malformed structural clock fields')
        result.append(text[index])
        index += 1
    require(len(pairs) == 1 and type(event['started_nanos']) is int
        and type(event['ended_nanos']) is int
        and pairs[0] == (event['started_nanos'], event['ended_nanos']),
        'Bind both raw JSON instants to the actual root metadata')
    return dict(event, metadata=''.join(result),
        started_nanos=0 if pairs[0][0] == 0 else '<validated recorded clock>',
        ended_nanos=0 if pairs[0][1] == 0 else '<validated recorded clock>')


def validate_list(value, kind):
    require(type(value) is dict and set(value) == LIST_FIELDS
        and type(value['data']) is list and type(value['loaded']) is bool
        and (value['total_count'] is None or type(value['total_count']) is int),
        'Retain complete SmartList data and independent load/total metadata')
    for name in ['aggregations', 'summary']:
        require(type(value[name]) is dict
            and all(type(key) is str and type(item) is str for key, item in value[name].items()),
            'Keep every typed statistical value')
    require(type(value['facets']) is dict, 'Keep the complete facet dictionary')
    for facet in value['facets'].values():
        validate_list(facet, 'compact')
    for entity in value['data']:
        if kind == 'compact':
            require(type(entity) is dict and all(type(item) is str for item in entity.values()),
                    'Keep complete typed compact-row values')
            continue
        require(type(entity) is dict and set(entity) == (PERSON_FIELDS if kind == 'person' else ORDER_FIELDS)
            and type(entity['id']) is int and type(entity['version']) is int,
            'Preserve complete typed identities, versions and selected field states')
        if kind == 'person':
            require(type(entity['name_loaded']) is bool
                and (entity['name'] is None or type(entity['name']) is str)
                and entity['orders_state'] in ['Loaded', 'Empty', 'NotLoaded'],
                'Distinguish scalar omission and all three relation load states')
            if entity['orders'] is not None:
                validate_list(entity['orders'], 'order')
        else:
            require(type(entity['priority_loaded']) is bool and type(entity['seller_loaded']) is bool
                and (entity['priority'] is None or type(entity['priority']) is int),
                'Retain child scalar and nested relation load states')
            seller = entity['seller']
            require(seller is None or (type(seller) is list and len(seller) == 2
                and all(type(number) is int for number in seller)),
                'Preserve exact nested seller identity and version')


def project_case(row, case):
    require(type(row) is dict and set(row) == {'id', 'value'} and row['id'] == case['id']
        and type(row['value']) is dict and set(row['value']) == VALUE_FIELDS,
        'Keep every ordered complete Top-N observation')
    value = row['value']
    require(value['source_unchanged'] is True and type(value['events']) is list
        and type(value['logs']) is list and type(value['physical_sql']) is list
        and all(type(sql) is str and sql for sql in value['physical_sql'])
        and (value['error'] is None or type(value['error']) is str),
        'Retain source reuse, physical SQL, metadata and errors')
    require(case['input']['logging'] is True or value['logs'] == [],
            'Do not force diagnostic logs for diagnostics-disabled inputs')
    if value['result'] is not None:
        validate_list(value['result'], 'person')
    for log in value['logs']:
        require(type(log) is dict and set(log) == LOG_FIELDS,
                'Keep all fifteen operator SQL-log fields')
    projected = copy.deepcopy(row)
    projected['value']['events'] = [project_event(event) for event in value['events']]
    return projected


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    raw = ORIGINAL.read_bytes()
    require(job.sha(raw) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(raw)),
        'Bind every original observation to its fresh unchanged compiler execution')
    corpus, cases = inputs()
    require(type(values) is dict and set(values) == {'input', 'cases'}
        and values['input'] == corpus.decode() and len(values['cases']) == len(cases),
        'Require all 3,072 actual original executions')
    for row, case in zip(values['cases'], cases):
        project_case(row, case)
    require(len(cases) == 3072 and all(row['value']['error'] is None for row in values['cases'])
        and sum(len(row['value']['events']) for row in values['cases']) == 5504
        and sum(len(row['value']['logs']) for row in values['cases']) == 2752
        and sum(len(row['value']['physical_sql']) for row in values['cases']) == 5504,
        'Keep every original graph, 5,504 callbacks/physical statements and 2,752 safe records')
    return values


def native_metadata(text):
    output, counts, index = [], collections.Counter(), 0
    while index < len(text):
        if text[index] == '"':
            end = quoted_end(text, index)
            output.append(text[index:end])
            index = end
            continue
        frame = next((frame for frame in NATIVE_FRAMES if text.startswith(frame, index)), None)
        if frame is not None:
            output.append(NATIVE_FRAMES[frame][0])
            counts[frame] += 1
            index += len(frame)
        else:
            output.append(text[index])
            index += 1
    return ''.join(output), counts


def adapt(values):
    result = copy.deepcopy(values)
    metadata_frames, log_frames = collections.Counter(), collections.Counter()
    for row in result['cases']:
        for event in row['value']['events']:
            event['metadata'], counts = native_metadata(event['metadata'])
            metadata_frames.update(counts)
        for log in row['value']['logs']:
            for index, frame in enumerate(log['trace_chain']):
                if frame in NATIVE_FRAMES:
                    log['trace_chain'][index] = NATIVE_FRAMES[frame][0]
                    log_frames[frame] += 1
    require(dict(metadata_frames) == dict(log_frames)
        == {frame: entry[1] for frame, entry in NATIVE_FRAMES.items()},
        'Adapt only complete 1,216 Orders and 256 Seller frames in each observation channel')
    return result


def cpp_observations(oracle, reference, source):
    return adapt(observations(oracle, reference, source))


def comparison(actual, expected):
    raw, cases = inputs()
    for values in [actual, expected]:
        require(type(values) is dict and set(values) == {'input', 'cases'}
            and values['input'] == raw.decode() and type(values['cases']) is list
            and len(values['cases']) == len(cases), 'Compare complete ordered input/result sets')
    records = []
    for actual_row, expected_row, case in zip(actual['cases'], expected['cases'], cases):
        current, original = project_case(actual_row, case), project_case(expected_row, case)
        current_bytes, original_bytes = canonical(current).encode(), canonical(original).encode()
        records.append(dict(id=case['id'], equal=current_bytes == original_bytes,
            actual_sha256=hashlib.sha256(current_bytes).hexdigest(),
            expected_sha256=hashlib.sha256(original_bytes).hexdigest(),
            differing_fields=sorted(name for name in VALUE_FIELDS
                if canonical(current['value'][name]) != canonical(original['value'][name]))))
    differing = [record['id'] for record in records if not record['equal']]
    return dict(equal=not differing, cases=records, differing_case_ids=differing,
        raw_observations_retained=True, physical_clocks_validated=True,
        comparison='All non-clock values and validated epoch/recorded distinctions are exact')


def compare(actual, expected):
    result = comparison(actual, expected)
    require(result['equal'] is True, 'Complete generated Top-N observations differ: '
        + str(len(result['differing_case_ids'])) + ' cases')
    return result
