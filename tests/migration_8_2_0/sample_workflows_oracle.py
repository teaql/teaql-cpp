"""Bind complete current sample execution, automatic schema and state scopes."""
import gzip
import json
import re

from constant_id_oracle import compiler_inputs
from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

CORPUS = ROOT / 'tests/parity/sample_workflows_corpus_8_2_0.json'
CORPUS_SHA256 = 'abfe84a677d6ea7926cf8bc267d311fc46b2a3b4b3a6b036618be164904d59cc'
ORIGINALS = {
    'relations': 'c4dec43901936adcf280608e89cfee4089fcc1c5e0bc1734c485d910e281c0cc',
    'state': '63c7e46bf4fd3552a76d8708c167fa26ea17931732254a79215b119746fe5630',
}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def fixtures():
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Preserve the complete current sample workflow corpus')
    data = job.strict_json(raw)
    job.require(data['schema'] == 'teaql.cpp.sample_workflows_cases.v1'
        and data['historical_expected_results_used'] is False
        and [row['kind'] for row in data['models']] == ['relations', 'state']
        and [row['family'] for row in data['groups']] == ['execution', 'failures', 'state'],
        'Keep both authentic models and every retained sample input family')
    cases = []
    for group, count in zip(data['groups'], [18, 28, 144]):
        path = ROOT / group['historical_input_artifact']
        previous_raw = path.read_bytes()
        job.require(job.sha(previous_raw) == group['historical_input_sha256'] and group['count'] == count,
                    'Keep exact historical input ancestry without importing expected results')
        previous = job.strict_json(gzip.decompress(previous_raw) if path.suffix == '.gz' else previous_raw)['cases']
        job.require(len(previous) == count, 'Retain all historical input cases')
        kind = 'state' if group['family'] == 'state' else 'relations'
        cases.extend(dict(id=f"{group['family']}/{index:03d}", family=group['family'], kind=kind,
                          input=row['input']) for index, row in enumerate(previous))
    cases.append(dict(id='automatic_schema/000', family='automatic_schema', kind='relations', input={}))
    job.require(len(cases) == 191 and canonical(cases) == canonical(data['cases'])
        and sum(row['input'].get('rounds', 0) for row in cases) == 68
        and sum(len(row['input']['picks']) for row in cases if row['kind'] == 'state') == 2304,
        'Preserve all 190 retained inputs, 68 actual calls, 2304 choices and separate schema responsibility')
    for model in data['models']:
        before, after = [ROOT / model[key] for key in ['source_model', 'model']]
        job.require(job.sha(before.read_bytes()) == model['source_model_sha256']
            and job.sha(after.read_bytes()) == model['model_sha256'], 'Bind both complete authentic model declarations')
        pattern = r'(<root\b[^>]*\bname=")[^"]+("[^>]*>)'
        job.require(len(list(re.finditer(pattern, before.read_text()))) == 1, 'Require one authentic model root')
        text = re.sub(pattern, lambda match: match.group(1) + 'cpp_sample_workflows_'
            + model['kind'] + '_8_2_0' + match.group(2), before.read_text(), count=1)
        text = text.replace('<root ', '<root teaql_rs_version="8.2.0" teaql_rs_generated_symbols="true" ', 1)
        job.require(after.read_text() == text, 'Preserve every relation, optional field and Checker declaration')
    helper = ROOT / data['value_fixture_source']
    state_source = ROOT / 'tests/parity/sample_workflows_state_8_2_0_original.rs'
    job.require(job.sha(helper.read_bytes()) == data['value_fixture_source_sha256']
        and state_source.read_bytes().count(b'mod fixture_value {\n' + helper.read_bytes() + b'\n}\n') == 1,
        'Bind the complete handwritten value fixture inside the actual original source')
    return raw, cases


def physical(value, explicit=False):
    job = load_worker()
    tables = {'platform_data', 'device_data', 'profile_data', 'school_data', 'teaql_id_space'}
    job.require(type(value) is dict and set(value) == tables | {'autocommit'}
        and type(value['autocommit']) is bool
        and all(value[table] is None or (type(value[table]) is list
            and all(type(row) is dict for row in value[table])) for table in tables),
        'Keep all modeled/root/ID-space tables, absence and transaction state')
    if explicit:
        for table in tables:
            fields = {'type_name', 'current_level'} if table == 'teaql_id_space' else (
                {'id', 'name', 'version'} if table == 'platform_data' else {'id', 'name', 'platform', 'version'})
            job.require(all(set(row) == fields for row in value[table] or []),
                        'Keep every explicit-schema physical business and version column')


def state_value(value, input_value):
    job = load_worker()
    job.require(type(value) is dict and set(value) == {'scale', 'seed', 'references', 'picks', 'generated', 'skipped', 'converted'}
        and value['scale'] == input_value['scale'] and type(value['seed']) is int
        and value['seed'] == input_value['seed'] and type(value['references']) is dict
        and type(value['picks']) is list and len(value['picks']) == len(input_value['picks']) == 16
        and type(value['generated']) is dict and type(value['skipped']) is list
        and len(value['skipped']) == len(input_value['skipped']) == 2
        and type(value['converted']) is list and len(value['converted']) == len(input_value['values']) == 8,
        'Keep all state, reference choices, counters, skips and conversion outcomes')
    for ids in value['references'].values():
        job.require(type(ids) is list and all(type(number) is int and 0 <= number < 2**64 for number in ids),
                    'Preserve ordered duplicate IDs and full unsigned identity values')
    for choice in value['picks']:
        job.require(set(choice) == {'ids', 'pick', 'unused'} and type(choice['ids']) is list
            and all(type(number) is int and 0 <= number < 2**64 for number in choice['ids'])
            and all(choice[name] is None or (type(choice[name]) is int and 0 <= choice[name] < 2**64)
                    for name in ['pick', 'unused']), 'Keep exact reference pools and nullable selection results')
    for item in value['skipped']:
        job.require(set(item) == {'entity', 'reason'} and all(type(v) is str for v in item.values()),
                    'Keep every full skipped reason, including empty entity names')
    job.require(all(type(number) is int and 0 <= number < 2**64 for number in value['converted'])
        and all(type(count) is int and count > 0 for count in value['generated'].values()),
        'Retain complete unsigned conversions and generated counts')


def observation_values(values, raw, cases, kind):
    job = load_worker()
    job.require(kind in ['relations', 'state'], 'Require a declared complete sample model scope')
    selected = [row for row in cases if row['kind'] == kind]
    job.require(len(selected) == (144 if kind == 'state' else 47), 'Keep the complete selected source model')
    keys = {'input', 'scope', 'cases', 'default_plan'} if kind == 'state' else {'input', 'scope', 'cases'}
    job.require(type(values) is dict and set(values) == keys and values['input'] == raw.decode()
        and values['scope'] == kind and type(values['cases']) is list and len(values['cases']) == len(selected),
        'Require every complete original model outcome without dropping schema failures')
    if kind == 'state':
        job.require(values['default_plan'] == dict(scale='Small', seed=0)
            and type(values['default_plan']['seed']) is int, 'Observe the actual small-plan constructor')
    for observed, case in zip(values['cases'], selected):
        job.require(set(observed) == {'id', 'value'} and observed['id'] == case['id'],
                    'Preserve all source case identities and order')
        value = observed['value']
        if kind == 'state':
            state_value(value, case['input'])
        elif case['family'] == 'automatic_schema':
            job.require(set(value) == {'before', 'after', 'after_close', 'error', 'root'}
                and (value['error'] is None or type(value['error']) is str)
                and (value['root'] is None or type(value['root']) is int),
                'Keep the complete actual automatic-schema outcome separately')
            for name in ['before', 'after', 'after_close']:
                physical(value[name])
        else:
            job.require(set(value) == {'rounds', 'after_close'} and type(value['rounds']) is list
                and len(value['rounds']) == case['input']['rounds'], 'Retain every actual invocation and post-close snapshot')
            physical(value['after_close'], explicit=True)
            for round_value in value['rounds']:
                job.require(set(round_value) == {'before', 'after', 'report', 'tables'}
                    and set(round_value['tables']) == {'device_data', 'profile_data', 'school_data'},
                    'Retain every complete report, historical row view and actual before/after state')
                physical(round_value['before'], explicit=True)
                physical(round_value['after'], explicit=True)
                report = round_value['report']
                job.require((set(report) == {'error'} and type(report['error']) is str and bool(report['error']))
                    or (set(report) == {'generated', 'skipped', 'error'} and report['error'] is None
                        and type(report['generated']) is dict and type(report['skipped']) is list),
                    'Keep genuine sample success, required-dependency skips and persistence failures distinct')
                job.require(all(type(rows) is list and all(type(row) is list and len(row) == 4 for row in rows)
                    for rows in round_value['tables'].values()), 'Keep every exact historical business row')
    return values


def raw_observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    kind = values['scope']
    job.require(kind in ORIGINALS, 'Require an actually compiled and executed complete current model')
    raw = (BASE / f'm6_sample_workflows_{kind}_original_worker.json').read_bytes()
    job.require(job.sha(raw) == ORIGINALS[kind] and canonical(oracle) == canonical(job.strict_json(raw)),
                'Keep every complete original compiler/runtime outcome exact')
    compiler_inputs(oracle)
    corpus, cases = fixtures()
    return observation_values(values, corpus, cases, kind)


def observations(oracle, reference, source, scope):
    job = load_worker()
    values = raw_observations(oracle, reference, source)
    raw, cases = fixtures()
    selected = [row for row in cases if (row['kind'] == 'state' if scope == 'state' else
        row['family'] == 'automatic_schema' if scope == 'automatic_schema' else
        row['family'] in ['execution', 'failures'])]
    expected_count = {'state': 144, 'automatic_schema': 1, 'execution': 46}
    job.require(scope in expected_count and len(selected) == expected_count[scope]
        and values['scope'] == ('state' if scope == 'state' else 'relations'),
        'Require an exact disjoint complete execution/schema/state partition')
    ids = {row['id'] for row in selected}
    observed = [row for row in values['cases'] if row['id'] in ids]
    job.require([row['id'] for row in observed] == [row['id'] for row in selected],
                'Preserve every complete selected source outcome and order')
    result = dict(input=raw.decode(), scope=scope, cases=observed)
    if scope == 'state':
        result['default_plan'] = values['default_plan']
    return result


def execution_observations(oracle, reference, source):
    return observations(oracle, reference, source, 'execution')


def automatic_observations(oracle, reference, source):
    return observations(oracle, reference, source, 'automatic_schema')


def state_observations(oracle, reference, source):
    return observations(oracle, reference, source, 'state')
