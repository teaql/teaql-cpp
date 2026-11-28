"""Complete shared public request/list/stream input and typed protocol contract."""
import itertools
import hashlib
import json
from pathlib import Path

from stream_capture_decision_contract import (COMMIT, ROOT, ContractError, digest,
    parse_result, same, strict_json)

HERE = Path(__file__).resolve().parent
CORPUS = HERE / 'shared_observation_corpus.json'
FIXTURE = HERE / 'original_shared_observation.rs'
SCHEMA = 'teaql.cpp.shared_observation.v1'
ORIGINAL_SEMANTIC_SHA256 = 'bfe62d81836f5c2c636f0998a8110ee89c555900525034d59beeeafd117f3953'
EXCEPTION = 'GENERATED_LIST_PANIC_CLEANUP_SCOPE_8_2_0'
SOURCES = ['teaql-runtime/src/telemetry_sql.rs', 'teaql-runtime/src/telemetry_stream.rs',
    'teaql-runtime/src/telemetry.rs', 'teaql-runtime/src/context.rs',
    'teaql-runtime/src/data_service/resolved.rs', 'teaql-runtime/src/runtime_logging.rs',
    'teaql-runtime/src/data_service/types.rs', 'teaql-data-service/src/lib.rs']


def canonical_cases():
    cases = []
    for kind in ['request', 'list', 'stream']:
        scenarios = [('unpolled', False, 'success'), ('cancel_pending', True, 'success')]
        scenarios += [('end', pause, outcome) for pause, outcome in itertools.product(
            [False, True], ['success', 'error', 'panic'])]
        if kind == 'stream':
            scenarios += [('one', pause, 'success') for pause in [False, True]]
        nesting = ['none'] if kind == 'request' else ['none', 'same', 'other']
        if kind == 'list':
            nesting.append('prebuilt')
        for noop, flip, diagnostics, nested, scenario in itertools.product(
                [False, True], [False, True], [[False], [True], [False, True, False, True]],
                nesting, scenarios):
            consume, pause, outcome = scenario
            data = dict(kind=kind, noop=noop, flip=flip, diagnostics=diagnostics,
                        nested=nested, consume=consume, pause=pause, outcome=outcome)
            name = f'{kind}_{int(noop)}{int(flip)}_' + ''.join(str(int(v)) for v in diagnostics)
            name += f'_{nested}_{consume}_{int(pause)}_{outcome}'
            cases.append({'name': name, 'input': data})
    return cases


def validate_corpus(value):
    if not same(value, {'schema': 'teaql.cpp.shared_observation_corpus.v1', 'cases': canonical_cases()}):
        raise ContractError('The complete canonical public observation corpus is required')
    return value['cases']


def validate_result(value, case):
    keys = {'before', 'values', 'returned_error', 'panic', 'pending', 'restored', 'active_after',
            'diagnostics_reads', 'starts', 'terminals', 'drops', 'work_polls', 'work_stops',
            'provider_calls', 'provider_polls', 'provider_stops'}
    if type(value) is not dict or set(value) != keys:
        raise ContractError('Incomplete public observation fields')
    for key in ['returned_error', 'panic', 'pending', 'restored']:
        if type(value[key]) is not bool:
            raise ContractError('A typed observation flag is required: ' + key)
    def count(number):
        return type(number) is int and 0 <= number <= 128
    if (not count(value['diagnostics_reads']) or type(value['before']) is not dict
            or set(value['before']) != {'starts', 'diagnostics_reads'}
            or not all(count(v) for v in value['before'].values())
            or type(value['active_after']) is not str or value['active_after']
            or not value['restored']):
        raise ContractError('Invalid lifecycle or activation restoration')
    for key in ['work_polls', 'work_stops', 'provider_polls', 'provider_stops']:
        if type(value[key]) is not list or len(value[key]) > 32 or any(type(v) is not str for v in value[key]):
            raise ContractError('Invalid complete poll/cleanup observation')
    if (type(value['values']) is not list or any(type(v) is not int or v not in [1, 2] for v in value['values'])
            or type(value['drops']) is not list or any(not count(v) for v in value['drops'])):
        raise ContractError('Invalid delivered identity or scope release')
    for key in ['starts', 'terminals', 'provider_calls']:
        if type(value[key]) is not list or len(value[key]) > 32:
            raise ContractError('Invalid complete operation observation')
    for start in value['starts']:
        if (type(start) is not dict or set(start) != {'id', 'family', 'name', 'attributes', 'parent'}
                or not count(start['id']) or any(type(start[k]) is not str for k in ['family', 'name', 'parent'])
                or type(start['attributes']) is not dict):
            raise ContractError('Malformed SDK operation')
        if (start['family'] != 'query' or start['name'] not in
                ['Probe.request', 'Probe.list', 'Probe.stream'] or not same(start['attributes'], {
                    'teaql.operation.family': 'query', 'teaql.operation.name': start['name'],
                    'teaql.entity.type': 'Probe'})):
            raise ContractError('Unexpected or incomplete SDK operation attributes')
    for terminal in value['terminals']:
        if (type(terminal) is not dict or set(terminal) != {'id', 'error', 'attributes'}
                or not count(terminal['id']) or terminal['error'] is not None and type(terminal['error']) is not str
                or type(terminal['attributes']) is not dict):
            raise ContractError('Malformed SDK terminal event')
        attributes = terminal['attributes']
        if (set(attributes) - {'teaql.result.cardinality'}
                or any(not count(v) for v in attributes.values())):
            raise ContractError('Invalid terminal cardinality or unsafe extra metadata')
    for call in value['provider_calls']:
        if (type(call) is not dict or set(call) != {'active', 'capture', 'debug'}
                or type(call['active']) is not str or any(type(call[k]) is not bool for k in ['capture', 'debug'])):
            raise ContractError('Malformed public provider request')
    if 'PRIVATE-OBSERVATION-ERROR' in str(value):
        raise ContractError('Private business error leaked into observation metadata')
    ids = list(range(len(value['starts'])))
    terminal_ids = [v['id'] for v in value['terminals']]
    if ([v['id'] for v in value['starts']] != ids or sorted(value['drops']) != ids
            or len(set(terminal_ids)) != len(terminal_ids) or not set(terminal_ids) <= set(ids)):
        raise ContractError('Every started scope must release once and complete at most once')
    return value


def observe(executable, case, environment=None):
    import hashlib
    import json
    import os
    import subprocess
    import tempfile
    env = dict(os.environ if environment is None else environment)
    env.update(TEAQL_LOG_ENDPOINT='off', TEAQL_TELEMETRY_ENABLED='false')
    with tempfile.TemporaryDirectory(prefix='teaql_shared_observation_case_') as owned:
        result = subprocess.run([str(Path(executable).resolve())], cwd=owned, env=env,
            input=json.dumps(case['input']) + '\n', text=True, capture_output=True, timeout=15)
    observation = validate_result(parse_result(result.returncode, result.stdout, result.stderr), case)
    return observation, {'stdout_sha256': hashlib.sha256(result.stdout.encode()).hexdigest(),
                         'stderr_sha256': hashlib.sha256(result.stderr.encode()).hexdigest()}


def reference_hashes():
    return {name: digest(ROOT / '.reference/teaql_rs_8_2_0' / name) for name in SOURCES}


def validate_expected(value, cases):
    if hashlib.sha256(json.dumps(value, sort_keys=True, separators=(',', ':')).encode()).hexdigest() != ORIGINAL_SEMANTIC_SHA256:
        raise ContractError('The complete sealed original observations changed')
    if (type(value) is not dict or set(value) != {'schema', 'runtime_commit', 'corpus_sha256',
            'fixture_sha256', 'source_sha256', 'observations'} or value['schema'] != SCHEMA
            or value['runtime_commit'] != COMMIT or value['corpus_sha256'] != digest(CORPUS)
            or value['fixture_sha256'] != digest(FIXTURE)
            or not same(value['source_sha256'], reference_hashes())
            or type(value['observations']) is not dict
            or set(value['observations']) != {case['name'] for case in cases}):
        raise ContractError('Exact source, complete corpus and original receipt required')
    for case in cases:
        validate_result(value['observations'][case['name']], case)
    return value['observations']


def cleanup_exception_case(case):
    data = case['input']
    return (data['kind'] == 'list' and data['noop'] is False
            and data['diagnostics'][0] is False and data['consume'] == 'end'
            and data['outcome'] == 'panic')


def compare_result(case, original, candidate):
    """Preserve all fields; allow only the user-approved cleanup activation."""
    validate_result(original, case)
    validate_result(candidate, case)
    if cleanup_exception_case(case):
        if original['work_stops'] != ['']:
            raise ContractError('The declared original cleanup boundary changed')
        expected = dict(original, work_stops=['Probe.list'])
        return EXCEPTION if same(candidate, expected) else None
    return 'exact' if same(candidate, original) else None
