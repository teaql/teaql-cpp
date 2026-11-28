"""Bind current original list/count composition and the native page facade."""
import collections
import copy

from build_page_convenience_corpus import make_corpus
from generated_query_oracle import validate_binding
import request_execution_oracle as request
from request_execution_quoted_fk_oracle import BAD_TOKEN, DECODE_ERROR, SQL_INPUTS, peer_key
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_page_convenience_original_worker.json'
ORIGINAL_SHA256 = 'fa8c0c7e67efda219abd1f0ec8121ffd6b6c9084c616d9ab565e5ac914e5c6e9'
CORPUS = ROOT / 'tests/parity/page_convenience_corpus_8_2_0.json'
CORPUS_SHA256 = 'c40e1104e37b94d5648fa2586c7c1e27bef598878ffdda6155e5fcbd3edb01bd'
RUN_FIELDS = {'value', 'total_count', 'aggregations', 'summary', 'facets', 'loaded',
              'source_unchanged', 'error'}
NATIVE_FRAMES = {frame: (value[0], 160) for frame, value in request.NATIVE_FRAMES.items()
                 if 'count_as(' in frame}
canonical = request.canonical


def inputs():
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256
        and canonical(job.strict_json(raw)) == canonical(make_corpus()),
        'Require all retained page inputs and every current page/count combination')
    for name, checksum in SQL_INPUTS.items():
        job.require(job.sha((ROOT / name).read_bytes()) == checksum,
                    'Preserve the actual physical schema and rows')
    return raw, job.strict_json(raw)['cases']


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    raw = ORIGINAL.read_bytes()
    job.require(job.sha(raw) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(raw)),
        'Retain every fresh original page counterpart and its compiler binding')
    corpus, cases = inputs()
    job.require(set(values) == {'input', 'cases'} and values['input'] == corpus.decode()
        and [(row['id'], row['family']) for row in values['cases']]
            == [(row['id'], row['family']) for row in cases],
        'Keep all ordered complete page observations')
    for row, case in zip(values['cases'], cases):
        value = row['value']
        job.require(set(row) == {'id', 'family', 'value'} and set(value) == {'runs', 'logs'}
            and len(value['runs']) == case['input'].get('rounds', 1),
            'Retain every initial and repeated real execution')
        for run in value['runs']:
            job.require(set(run) == RUN_FIELDS and run['source_unchanged'] is True
                and (run['loaded'] is None or type(run['loaded']) is bool),
                'Preserve all SmartList metadata, errors and reusable request state')
        for log in value['logs']:
            job.require(set(log) == request.LOG_FIELDS and type(log['trace']) is list
                and type(log['trace_chain']) is list, 'Retain every complete SQL record')
    job.require(len(values['cases']) == 3328
        and sum(len(row['value']['runs']) for row in values['cases']) == 5248
        and sum(len(row['value']['logs']) for row in values['cases']) == 8064,
        'Require all 3,328 inputs, 5,248 calls and 8,064 SQL records')
    return values


def adapt(values, cases):
    job = load_worker()
    result = copy.deepcopy(values)
    peers = {peer_key(case): row for case, row in zip(cases, result['cases'])
             if case['input']['minimal']}
    frames, affected, recovered, sql_records = collections.Counter(), [], [], 0
    for case, row in zip(cases, result['cases']):
        changed = False
        for log in row['value']['logs']:
            for index, frame in enumerate(log['trace_chain']):
                if frame in NATIVE_FRAMES:
                    log['trace_chain'][index] = NATIVE_FRAMES[frame][0]
                    frames[frame] += 1
            if BAD_TOKEN in log['sql']:
                job.require(case['input']['entity'] == 'line' and not case['input']['minimal'],
                            'Keep the quoted identifier exception inside its original full Line projection')
                for field in ['sql', 'debug_sql', 'pretty_sql']:
                    job.require(log[field].count(BAD_TOKEN) == 1
                        and log[field].count(BAD_TOKEN + ' AS order_id') == 1,
                        'Change only the witnessed foreign-key projection token')
                    log[field] = log[field].replace(BAD_TOKEN + ' AS order_id', '"order" AS order_id')
                changed = True
                sql_records += 1
        for index, run in enumerate(row['value']['runs']):
            if run['error'] == DECODE_ERROR:
                peer = peers[peer_key(case)]
                counterpart = peer['value']['runs'][index]
                job.require(changed and counterpart['error'] is None,
                            'Use only the successful original minimal projection of the identical input')
                row['value']['runs'][index] = copy.deepcopy(counterpart)
                recovered.append(dict(id=row['id'], run=index, minimal_counterpart=peer['id']))
        if changed:
            affected.append(row['id'])
    job.require(dict(frames) == {frame: value[1] for frame, value in NATIVE_FRAMES.items()}
        and len(affected) == 254 and sql_records == 332 and len(recovered) == 284,
        'Keep exactly 640 native frames, 254 exception inputs, 332 projections and 284 decoder failures')
    return result, dict(exception='quoted_fk_column_identity', case_ids=affected,
        sql_records=sql_records, recovered_runs=recovered,
        authority='docs/quoted_fk_compatibility_exception_5_0_6.md',
        current_original_sha256=ORIGINAL_SHA256)


def cpp_observations(oracle, reference, source):
    _, cases = inputs()
    return adapt(observations(oracle, reference, source), cases)[0]


def compare(actual, expected):
    request.compare(actual, expected)
