"""Admit complete current constant temporal outcomes and owned clock evidence."""
import gzip
import json
from pathlib import Path
import re

from constant_id_oracle import compiler_inputs
from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

CORPUS = ROOT / 'tests/parity/constant_temporal_corpus_8_2_0.json'
CORPUS_SHA256 = '4c0821e8e53363ed17a04f85a431778dbf8d25e08cd3743c671d60daccbeba4a'
KINDS = ['required', 'optional']
ORIGINALS = {
    'required': 'e44f15d4a771c68286f58e704b586ba2aa22678496f0b1ca655955003538e761',
}
CLOCKS = {
    'required': '60b3580fe11dbcf7aa4bdd5bf67940fc5e03acb925544b3d5b04a70944704465',
}
REFUSALS = {
    'optional': '092dd9b1eb696c851bad4d63a5e2bdbc223de1e03eede72fca8227a1f4688a4a',
}
REFUSAL_CLOCKS = {
    'optional': 'ed0ef8dea2b94a6055b9b5b8a1bd852aa4758cc683e17f042fb885711c5625ae',
}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def fixtures(kind):
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Keep every complete temporal input')
    data = job.strict_json(raw)
    job.require(data['schema'] == 'teaql.cpp.constant_temporal_cases.v1'
        and data['historical_expected_results_used'] is False
        and data['historical_runtime_models'] == ['required']
        and [model['kind'] for model in data['models']] == KINDS,
        'Keep current model dispositions separate from historical runtime acceptance')
    previous = ROOT / data['historical_input_artifact']
    job.require(job.sha(previous.read_bytes()) == data['historical_input_sha256'],
                'Preserve the full retained temporal stimulus artifact')
    historical = job.strict_json(gzip.decompress(previous.read_bytes()))['cases']
    expected = [dict(id=f'{name}/{index:04d}', kind=name, input=row['input'])
                for name in KINDS for index, row in enumerate(historical)]
    job.require(len(historical) == 1728 and sum(row['input']['rounds'] for row in historical) == 2592
        and canonical(data['cases']) == canonical(expected),
        'Retain every factory, state, log switch, independent clock and advancing round')
    for model in data['models']:
        before, after = [ROOT / model[name] for name in ['source_model', 'model']]
        job.require(job.sha(before.read_bytes()) == model['source_model_sha256']
            and job.sha(after.read_bytes()) == model['model_sha256'], 'Bind both authentic temporal declarations')
        pattern = r'(<root\b[^>]*\bname=")[^"]+("[^>]*>)'
        job.require(len(list(re.finditer(pattern, before.read_text()))) == 1, 'Require an authentic model root')
        text = re.sub(pattern, lambda match: match.group(1) + 'cpp_constant_temporal_'
            + model['kind'] + '_8_2_0' + match.group(2), before.read_text(), count=1)
        text = text.replace('<root ', '<root teaql_rs_version="8.2.0" teaql_rs_generated_symbols="true" ', 1)
        job.require(after.read_text() == text, 'Preserve all Timestamp, optional, automatic and string seeds')
    clock = ROOT / data['clock_source']
    job.require(job.sha(clock.read_bytes()) == data['clock_source_sha256'], 'Keep the admitted test-only clock source')
    selected = [row for row in expected if row['kind'] == kind]
    job.require(len(selected) == 1728, 'Require a complete selected temporal family')
    return raw, selected


def clock_binding(kind):
    job = load_worker()
    path = BASE / f'm6_constant_temporal_{kind}_original_clock.json'
    raw = path.read_bytes()
    job.require(kind in CLOCKS and job.sha(raw) == CLOCKS[kind], 'Bind exact current owned clock evidence')
    value = job.strict_json(raw)
    validate_clock_record(value)
    return value


def validate_clock_record(value, success=True):
    job = load_worker()
    job.require(type(success) is bool, 'Require an explicit terminal clock-run disposition')
    job.require(value['schema'] == 'teaql.cpp.current_sample_clock_run.v1'
        and value['complete'] is success and value['owned_directory_removed'] is True
        and not Path(value['owned_directory']).exists()
        and value['driver_source'] == (ROOT / 'tests/migration_8_2_0/run_sample_clock_probe.py').read_text()
        and value['clock_source_sha256'] == job.sha(Path(value['clock_source']).read_bytes())
        and value['compiler_sha256'] == job.sha(Path(value['compiler']).read_bytes())
        and value['clock_binary_sha256'] == '59aae9689b2e0609f15d1090d9b923889158c79b198d39eb39c6b64595b5ac00'
        and [(step['label'], step['exit_code']) for step in value['steps']] == [
            ('clock_compiler_version', 0), ('clock_compile', 0), ('qualification', 0 if success else 1)],
        'Require terminal pinned clock compilation/execution and complete owned cleanup')
    command = value['steps'][1]['command']
    job.require(command == [value['compiler'], '-std=c++20', '-shared', '-fPIC', '-O2', '-g0',
        value['clock_source'], '-o', str(Path(value['owned_directory']) / 'libsample_clock.so')]
        and value['steps'][0]['command'] == [value['compiler'], '--version']
        and value['steps'][0]['stdout'].startswith('clang version 23.1.3 ')
        and type(value['clock_binary_bytes_removed']) is int and value['clock_binary_bytes_removed'] > 0,
        'Preserve exact pinned clock compile flags, source, version and removed library')
    return value


def snapshot(value, kind):
    job = load_worker()
    job.require(type(value) is dict
        and set(value) == {'platform_data', 'priority_data', 'label_data', 'teaql_id_space'}
        and all(type(rows) is list and all(type(row) is dict for row in rows) for rows in value.values()),
        'Preserve complete physical temporal/root/dependent/ID-space tables')
    columns = {
        'platform_data': {'id', 'name', 'created_at', 'updated_at', 'version'},
        'priority_data': {'id', 'platform', 'name', 'code', 'instant', 'clock', 'optional_clock', 'created_at', 'updated_at', 'version'},
        'label_data': {'id', 'platform', 'priority', 'code', 'version'},
        'teaql_id_space': {'type_name', 'current_level'},
    }
    if kind == 'optional':
        columns['priority_data'].add('optional_instant')
    for table, fields in columns.items():
        job.require(all(set(row) == fields for row in value[table]), 'Retain every scalar, optional, time and version column')


def observation_values(values, raw, cases, kind):
    job = load_worker()
    job.require(type(values) is dict and set(values) == {'input', 'kind', 'cases', 'boundaries'}
        and values['input'] == raw.decode() and values['kind'] == kind
        and type(values['cases']) is list and len(values['cases']) == len(cases) == 1728,
        'Keep every complete current temporal outcome and separate epoch boundaries')
    boundary_inputs = [(wall, mode) for wall in [-1001, -1, 0, 1, 1790812800123]
                       for mode in ['timestamp', 'utc', 'negative_value']]
    job.require(type(values['boundaries']) is list and len(values['boundaries']) == 15,
                'Preserve all actual clock API boundary observations')
    for value, (wall, mode) in zip(values['boundaries'], boundary_inputs):
        job.require(set(value) == {'wall_millis', 'mode', 'failed', 'value'}
            and type(value['wall_millis']) is int and value['wall_millis'] == wall and value['mode'] == mode
            and type(value['failed']) is bool
            and value['failed'] is (wall < 0 and mode != 'negative_value'),
            'Keep exact clock boundary identity/order and actual pre-epoch failure membership')
        if value['failed']:
            job.require(wall < 0 and mode != 'negative_value' and value['value'] is None,
                        'Only actual pre-epoch system-clock calls may fail')
        else:
            expected = [-1, -1] if mode == 'negative_value' else [wall]
            job.require(type(value['value']) is list
                and all(type(number) is int for number in value['value']) and value['value'] == expected,
                'Keep every actual signed Timestamp/UTC boundary value')
    for observed, case in zip(values['cases'], cases):
        job.require(set(observed) == {'id', 'value'} and observed['id'] == case['id'],
                    'Preserve all current temporal case identities and order')
        value, input_value = observed['value'], case['input']
        job.require(type(value) is dict and type(value['wall_millis']) is int
            and type(value['system_wall_millis']) is int
            and value['wall_millis'] == value['system_wall_millis'] == input_value['wall_millis']
            and value['monotonic_advances'] is True, 'Admit both wall clocks while preserving monotonic execution')
        base = {'wall_millis', 'system_wall_millis', 'monotonic_advances'}
        if 'warmup_error' in value:
            job.require(set(value) == base | {'warmup_error'} and type(value['warmup_error']) is str
                and bool(value['warmup_error']), 'Retain a genuine warmup failure without inventing runtime rounds')
            continue
        job.require(set(value) == base | {'rounds'} and type(value['rounds']) is list
            and len(value['rounds']) == input_value['rounds'], 'Preserve every actual fresh-Context round')
        for index, round_value in enumerate(value['rounds']):
            job.require(set(round_value) == {'before', 'after', 'after_close', 'error', 'root',
                'business_millis', 'wall_millis', 'evidence', 'logs'}
                and type(round_value['wall_millis']) is int
                and round_value['wall_millis'] == input_value['wall_millis'] + (index + 1) * input_value['tick_per_round']
                and type(round_value['business_millis']) is int
                and round_value['business_millis'] == input_value['business_millis']
                and (round_value['error'] is None or type(round_value['error']) is str)
                and (round_value['root'] is None or type(round_value['root']) is int),
                'Keep independent wall/business times, complete errors, roots and post-close state')
            for name in ['before', 'after', 'after_close']:
                snapshot(round_value[name], kind)
            job.require(type(round_value['evidence']) is list and type(round_value['logs']) is list,
                        'Keep all ordered Fix evidence and actual SQL records')
            for item in round_value['evidence']:
                job.require(set(item) == {'entity', 'path', 'source', 'label'}, 'Keep complete retained public Fix evidence')
            for entry in round_value['logs']:
                job.require(set(entry) == {'sql', 'params', 'comment', 'purpose', 'audit_as'}
                    and type(entry['sql']) is str and type(entry['params']) is list,
                    'Retain exact SQL, typed bindings and all retained intent diagnostics')
    return values


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    kind = values['kind']
    job.require(kind in ORIGINALS, 'Require an actually executed complete current original')
    raw = (BASE / f'm6_constant_temporal_{kind}_original_worker.json').read_bytes()
    job.require(job.sha(raw) == ORIGINALS[kind] and canonical(oracle) == canonical(job.strict_json(raw)),
                'Keep the exact complete original compiler/runtime evidence')
    compiler_inputs(oracle)
    clock_binding(kind)
    corpus, cases = fixtures(kind)
    return observation_values(values, corpus, cases, kind)


def source_boundary(record, kind='optional'):
    job = load_worker()
    job.require(kind in REFUSALS, 'Require a current actual source refusal')
    path = BASE / f'm6_constant_temporal_{kind}_original_worker.json'
    raw = path.read_bytes()
    job.require(job.sha(raw) == REFUSALS[kind] and canonical(record) == canonical(job.strict_json(raw)),
                'Keep the exact complete current optional-Timestamp compiler disposition')
    model = ROOT / f'tests/migration_8_2_0/models/constant_temporal/{kind}.xml'
    job.require(record['complete'] is True and record['outcome'] == 'compiler_refusal'
        and record['model_sha256'] == job.sha(model.read_bytes())
        and record['owned_directory_removed'] is True and record['publication_directory_removed'] is True
        and record['references_before'] == record['references_after']
        and record['original_sources_before'] == record['original_sources_after']
        and 'cpp_sources' not in record and 'maintainer_probe' not in record
        and record['compiler_errors'] == [dict(code='E0308', message='mismatched types')] * 4
        and [(step['label'], step['exit_code']) for step in record['steps']
             if step['label'] == 'original_compile'] == [('original_compile', 101)],
        'Require four genuine generated optional-setter type errors before observer/C++ publication')
    parent = job.strict_json((BASE / f'm6_constant_temporal_{kind}_original.json').read_bytes())
    job.require(parent['complete'] is False and parent['owned_directory_removed'] is True
        and parent['worker_receipt_sha256'] == job.sha(raw)
        and parent.get('generated_sources', {}) == {}
        and not (BASE / f'm6_constant_temporal_{kind}_cpp').exists(),
        'A rejected original cannot publish a usable current C++ SDK')
    clock_raw = (BASE / f'm6_constant_temporal_{kind}_original_clock.json').read_bytes()
    job.require(kind in REFUSAL_CLOCKS and job.sha(clock_raw) == REFUSAL_CLOCKS[kind],
                'Keep the exact unsuccessful wrapper separate from successful runtime clock evidence')
    validate_clock_record(job.strict_json(clock_raw), success=False)
    return record['compiler_errors']
