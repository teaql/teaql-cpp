"""Admit complete current constant-identity bootstrap observations."""
import gzip
import json
import re

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

CORPUS = ROOT / 'tests/parity/constant_id_corpus_8_2_0.json'
CORPUS_SHA256 = '10342a193a408bf6069300bf8a80ff5de1d1f0d49352f257d9b7e0162dec0890'
WORKER_SHA256 = '0b44c898cf25ad2e9f366a26ea5680bb143475ebddb914353d9c55adbe9e41dc'
FRONTEND = BASE / 'm6_constant_id_frontend_pipeline.json'
FRONTEND_SHA256 = 'd1901ac11b3af13c1c8c5e84a0db4d240471048460d9a48a6f26fdaf7d9735b1'
KINDS = ['signed_overflow', 'unsigned_max', 'zero', 'signed_max', 'fallback_text',
         'default_missing', 'positive', 'negative_one', 'negative_min', 'duplicate']
ORIGINALS = {
    'signed_overflow': '135bb9c785f36806565b79263328a5bcca281b528d484c30a433ead065de463f',
    'unsigned_max': 'bc78f296d8681bc9617f8ad2815a3533881dafc42689f80003e91d390dcc3893',
    'zero': '19477a7dbd3fb0c1f2256d1c9be79f7dfb5b0145db95f76f31e10792681d756a',
    'signed_max': 'd38c617b38e0f0a8bb00f147549e110ef3cf97919e31ced8ad00f8541b3fd9d1',
    'fallback_text': 'b0bd162b25e491773068b4b61440b89081ca0158af234c490da0773b22962b94',
    'default_missing': 'aa4d727a8468b60c4077d76d284daa206404f662d5a05ba301e9de572662db70',
    'positive': '86245db8c47a34cf7713f28c08cf174f0b8eb46146dc66117f9f35008e78c26e',
}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def fixtures(kind):
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Keep the complete constant identity inputs')
    data = job.strict_json(raw)
    job.require(data['schema'] == 'teaql.cpp.constant_id_cases.v1'
        and data['historical_expected_results_used'] is False
        and [model['kind'] for model in data['models']] == KINDS,
        'Keep all ten actual identity declarations without historical expected values')
    previous = ROOT / data['historical_input_artifact']
    job.require(job.sha(previous.read_bytes()) == data['historical_input_sha256'],
                'Preserve the original complete identity stimulus artifact')
    original = job.strict_json(gzip.decompress(previous.read_bytes()))['cases']
    counts = {}
    cases = []
    for row in original:
        name = row['model']
        index = counts.get(name, 0)
        counts[name] = index + 1
        cases.append(dict(id=f'{name}/{index:03d}', kind=name, input=row['input']))
    job.require(counts == dict.fromkeys(KINDS[:7], 72) and len(cases) == 504
        and sum(row['input']['rounds'] for row in cases) == 1008
        and canonical(cases) == canonical(data['cases']), 'Preserve all exact identity states, factories and one/two/three rounds')
    for model in data['models']:
        before, after = [ROOT / model[name] for name in ['source_model', 'model']]
        job.require(job.sha(before.read_bytes()) == model['source_model_sha256']
            and job.sha(after.read_bytes()) == model['model_sha256'], 'Preserve both authentic identity model hashes')
        pattern = r'(<root\b[^>]*\bname=")[^"]+("[^>]*>)'
        job.require(len(list(re.finditer(pattern, before.read_text()))) == 1,
                    'Require one exact retained model root declaration')
        expected = re.sub(pattern, lambda match: match.group(1) + 'cpp_constant_id_' + model['kind'] + '_8_2_0' + match.group(2), before.read_text(), count=1)
        expected = expected.replace('<root ', '<root teaql_rs_version="8.2.0" teaql_rs_generated_symbols="true" ', 1)
        job.require(after.read_text() == expected, 'Preserve every signed, overflow, duplicate, zero and fallback literal')
    selected = [case for case in cases if case['kind'] == kind]
    job.require(len(selected) == 72, 'Retain the complete source-compilable identity family')
    return raw, selected


def compiler_inputs(oracle):
    job = load_worker()
    job.require(oracle['worker_sha256'] == WORKER_SHA256 and oracle['maintenance_sqlite_observer'] is True
        and 'maintenance_log_observer' not in oracle, 'Require the exact six-artifact SQLite maintenance mode')
    artifacts = oracle['maintainer_probe']['artifacts']
    job.require(type(artifacts) is dict and len(artifacts) == 6
        and all(type(path) is str and re.fullmatch('[0-9a-f]{64}', checksum)
                for path, checksum in artifacts.items()), 'Bind all six exact original artifact identities')
    aliases = {'domain', 'teaql_core', 'serde_json', 'teaql_runtime', 'teaql_provider_sqlite', 'rusqlite'}
    for label in ['observer_compile', 'configuration_observer_compile', 'scalar_observer_compile',
                  'native_metadata_observer_compile', 'maintainer_probe_compile']:
        steps = [step for step in oracle['steps'] if step['label'] == label]
        job.require(len(steps) == 1 and steps[0]['exit_code'] == 0, 'Require terminal original compilation')
        command = steps[0]['command']
        selected = [command[index + 1].split('=', 1) for index, word in enumerate(command) if word == '--extern']
        job.require(len(selected) == 6 and {name for name, path in selected} == aliases
            and {path for name, path in selected} == set(artifacts), 'Use one identical original artifact set in all phases')


def snapshot(value):
    job = load_worker()
    job.require(type(value) is dict and set(value) == {'platform', 'status', 'ids'}
        and all(entry is None or (type(entry) is list and all(type(row) is dict for row in entry))
                for entry in value.values()), 'Retain complete physical tables, IDs, missing tables and NULL')
    for table, columns in [('platform', {'id', 'name', 'version'}),
                           ('status', {'id', 'code', 'platform', 'version'}),
                           ('ids', {'type_name', 'current_level'})]:
        job.require(all(set(row) == columns for row in value[table] or []),
                    'Retain all physical identity, business and version columns')


def observation_values(values, raw, cases, kind):
    job = load_worker()
    job.require(type(values) is dict and set(values) == {'input', 'kind', 'cases'}
        and values['input'] == raw.decode() and values['kind'] == kind
        and type(values['cases']) is list and len(values['cases']) == len(cases) == 72,
        'Keep every complete current identity input and outcome')
    for observed, case in zip(values['cases'], cases):
        value = observed['value']
        job.require(set(observed) == {'id', 'value'} and observed['id'] == case['id']
            and set(value) == {'warmup_error', 'rounds'}
            and (value['warmup_error'] is None or type(value['warmup_error']) is str)
            and len(value['rounds']) == case['input']['rounds'], 'Retain all warmup failures and actual Context rounds')
        for round_value in value['rounds']:
            job.require(set(round_value) == {'before', 'after', 'after_close', 'error', 'root'}
                and (round_value['error'] is None or type(round_value['error']) is str)
                and type(round_value['root']) is int and 0 <= round_value['root'] < 2**64,
                'Preserve physical state, active root and complete bootstrap errors')
            for name in ['before', 'after', 'after_close']:
                snapshot(round_value[name])
    return values


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    kind = values['kind']
    job.require(kind in ORIGINALS, 'Require an actually observed complete current original model')
    raw = (BASE / f'm6_constant_id_{kind}_original_worker.json').read_bytes()
    job.require(job.sha(raw) == ORIGINALS[kind] and canonical(oracle) == canonical(job.strict_json(raw)),
                'Keep the full original compiler/runtime evidence exact')
    compiler_inputs(oracle)
    corpus, cases = fixtures(kind)
    return observation_values(values, corpus, cases, kind)


def frontend_observations(pipeline):
    job = load_worker()
    raw = FRONTEND.read_bytes()
    job.require(job.sha(raw) == FRONTEND_SHA256
        and canonical(pipeline) == canonical(job.strict_json(raw))
        and pipeline['complete'] is True
        and [case['kind'] for case in pipeline['cases']] == KINDS[7:],
        'Retain all three complete current identity compiler refusals')
    negative_codes = (['RUST_COMPILER_ERROR'] * 3 + ['E0425'] * 11
        + ['E0600', 'E0610', 'E0599', 'E0599', 'E0599', 'E0599', 'E0689',
           'E0599', 'E0600', 'E0600', 'E0599', 'E0599', 'E0689']
        + ['RUST_COMPILER_ERROR'] * 2)
    result = []
    for case in pipeline['cases']:
        parent_path, worker_path = [ROOT / case[name] for name in ['parent_receipt', 'worker_receipt']]
        parent_raw, worker_raw = parent_path.read_bytes(), worker_path.read_bytes()
        job.require(job.sha(parent_raw) == case['parent_sha256']
            and job.sha(worker_raw) == case['worker_sha256'], 'Bind exact identity compiler receipts')
        parent, worker = [job.strict_json(value) for value in [parent_raw, worker_raw]]
        job.require(case['exit_code'] == 1 and case['published_files'] == {}
            and case['output_exists'] is False and parent['complete'] is False
            and parent['owned_directory_removed'] is True
            and worker['owned_directory_removed'] is True
            and worker['publication_directory_removed'] is True
            and worker['worker_sha256'] == WORKER_SHA256
            and worker['references_before'] == worker['references_after']
            and worker['original_sources_before'] == worker['original_sources_after'],
            'Rejected identities cannot publish a C++ SDK, leak outputs or mutate original sources')
        steps = [step for step in worker['steps'] if step['label'] == 'original_compile']
        job.require(worker['complete'] is True and worker['outcome'] == 'compiler_refusal'
            and len(steps) == 1 and steps[0]['exit_code'] != 0,
            'Require an actual source compiler refusal, not a runtime oracle')
        errors = job.compiler_errors(steps[0]['stdout'], worker['original_package_id'])
        codes = ['E0592', 'E0592'] if case['kind'] == 'duplicate' else negative_codes
        job.require([error['code'] for error in errors] == codes,
                    'Keep all negative-declaration or duplicate-method compiler diagnostics')
        result.append(dict(kind=case['kind'], stage='original_compiler',
                           errors=errors, cpp_sdk_published=False))
    return result

