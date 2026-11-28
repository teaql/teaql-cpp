"""Admit complete fresh metadata/bootstrap observations and authentic input ancestry."""
import gzip
import json
import re

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

CORPUS = ROOT / 'tests/parity/constant_metadata_corpus_8_2_0.json'
CORPUS_SHA256 = '57e4b1132ddad7d4ec15d6f75e3b5d2238b8b40c5e02e30c3808339bfd39ba71'
WORKER_SHA256 = '0b44c898cf25ad2e9f366a26ea5680bb143475ebddb914353d9c55adbe9e41dc'
FRONTEND = BASE / 'm6_constant_metadata_frontend_pipeline.json'
FRONTEND_SHA256 = 'b08bca18c61138a95c80934bd9ee3fd5deb4d84b82dcdc27798d92bb027eb394'
KINDS = ['missing_identifier', 'unknown_identifier', 'no_candidates', 'empty_identifier_value',
    'missing_identifier_value', 'missing_seed_field', 'comma_identifier_value', 'unicode_identifier_value',
    'no_root', 'multiple_roots', 'multiple_roots_reversed', 'candidate_name_collision', 'malformed_xml']
ORIGINALS = {
    'unicode_identifier_value': '5d4cc92977fc59fcee3d22fc232619e61e59affc0a2928f33bd377eacff20822',
    'comma_identifier_value': '79b098d377df57b9b49f1749975c5aa3c26f2992cfcb8885aa7165ab626bdd3e',
    'missing_seed_field': 'dee83b99c1602d217d3054748ac4681df927711f307de82df182d866faca3e71',
    'missing_identifier_value': '92109add6ddcb1150e6f0bb7dcc75c70622bdbd01047eedb829f11feb53f6a05',
    'empty_identifier_value': '5694f1df4d8d8f01483d69d4015ac8152a937be5bbae10442f978f336605512a',
    'no_candidates': '9c30dab8c238be5ff76dd9d6a59a1eda0938d9425d3811833b21504cceb40fb1',
    'missing_identifier': 'ac8f639567e615d8574107132900c4260beea80a41503624a0515eb1ca69e6ae',
    'unknown_identifier': '8822ba76b26436280ce8d20a76b85abb245c4ee7b69404cbb813be9b9b207c17',
}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def fixtures(kind):
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Keep the complete metadata input and declaration matrix')
    data = job.strict_json(raw)
    job.require(data['schema'] == 'teaql.cpp.constant_metadata_cases.v1'
        and data['historical_expected_results_used'] is False
        and [model['kind'] for model in data['models']] == KINDS
        and [(group['kind'], group['count']) for group in data['groups']] == [(name, 96) for name in KINDS[:8]],
        'Keep all thirteen declarations and eight authentic historical runtime families')
    cases = []
    for group in data['groups']:
        source = ROOT / group['historical_input_artifact']
        job.require(job.sha(source.read_bytes()) == group['historical_input_sha256'],
                    'Preserve the exact historical stimulus artifact')
        values = job.strict_json(gzip.decompress(source.read_bytes()))['cases']
        job.require(len(values) == 96, 'Preserve every declared metadata stimulus')
        cases.extend(dict(id=f"{group['kind']}/{index:03d}", kind=group['kind'], input=value['input'])
                     for index, value in enumerate(values))
    job.require(len(cases) == 768 and canonical(cases) == canonical(data['cases']),
                'Keep every module, database state, round and diagnostic switch')
    for model in data['models']:
        before, after = [ROOT / model[name] for name in ['source_model', 'model']]
        job.require(job.sha(before.read_bytes()) == model['source_model_sha256']
            and job.sha(after.read_bytes()) == model['model_sha256'], 'Preserve both authentic model identities')
        pattern = r'(<root\b[^>]*\bname=")[^"]+("[^>]*>)'
        job.require(len(list(re.finditer(pattern, before.read_text()))) == 1,
                    'Retain the actual original root declaration, including malformed XML')
        expected = re.sub(pattern, lambda match: match.group(1) + 'cpp_constant_metadata_' + model['kind'] + '_8_2_0' + match.group(2), before.read_text(), count=1)
        expected = expected.replace('<root ', '<root teaql_rs_version="8.2.0" teaql_rs_generated_symbols="true" ', 1)
        job.require(after.read_text() == expected, 'Change only current namespace/version/symbol flags; preserve every literal and malformed input')
    selected = [case for case in cases if case['kind'] == kind]
    job.require(len(selected) == 96, 'A runtime observation must retain its full declared family')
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


def observation_values(values, raw, cases, kind):
    job = load_worker()
    job.require(type(values) is dict and set(values) == {'input', 'kind', 'cases'}
        and values['input'] == raw.decode() and values['kind'] == kind
        and type(values['cases']) is list and len(values['cases']) == len(cases) == 96,
        'Preserve every current input and complete ordered result')
    for observed, case in zip(values['cases'], cases):
        value = observed['value']
        job.require(set(observed) == {'id', 'value'} and observed['id'] == case['id']
            and set(value) == {'warmup_error', 'rounds'}
            and (value['warmup_error'] is None or type(value['warmup_error']) is str)
            and len(value['rounds']) == case['input']['rounds'], 'Keep all warmup errors and Context rounds')
        for round_value in value['rounds']:
            job.require(set(round_value) == {'before', 'after', 'after_close', 'error', 'root', 'values', 'query_error', 'logs'},
                        'Keep complete bootstrap, Q/E, errors and post-close observations')
            for name in ['before', 'after', 'after_close']:
                snapshot(round_value[name])
            job.require(type(round_value['values']) is list and type(round_value['logs']) is list,
                        'Keep ordered typed rows and actual SQL entries')
            for row in round_value['values']:
                job.require(set(row) == {'id', 'version', 'name', 'code', 'expression'},
                            'Retain all typed scalar and E values')
            for entry in round_value['logs']:
                job.require(set(entry) == {'sql', 'params', 'comment', 'purpose', 'audit_as'}
                    and type(entry['sql']) is str and type(entry['params']) is list,
                    'Keep exact SQL, bindings and intent')
    return values


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    kind = values['kind']
    job.require(kind in ORIGINALS, 'Require an actually observed complete current original model')
    raw = (BASE / f'm6_constant_metadata_{kind}_original_worker.json').read_bytes()
    job.require(job.sha(raw) == ORIGINALS[kind] and canonical(oracle) == canonical(job.strict_json(raw)),
                'Keep the full original compiler/runtime evidence exact')
    compiler_inputs(oracle)
    corpus, cases = fixtures(kind)
    return observation_values(values, corpus, cases, kind)


def frontend_observations(pipeline):
    job = load_worker()
    raw = FRONTEND.read_bytes()
    job.require(job.sha(raw) == FRONTEND_SHA256 and canonical(pipeline) == canonical(job.strict_json(raw))
        and pipeline['complete'] is True and [case['kind'] for case in pipeline['cases']] == KINDS[8:],
        'Retain all five actual configured-pipeline frontend dispositions')
    values = []
    for case in pipeline['cases']:
        parent_path, worker_path = [ROOT / case[name] for name in ['parent_receipt', 'worker_receipt']]
        parent_raw, worker_raw = parent_path.read_bytes(), worker_path.read_bytes()
        job.require(job.sha(parent_raw) == case['parent_sha256']
            and job.sha(worker_raw) == case['worker_sha256'], 'Bind exact frontend compiler receipts')
        parent, worker = [job.strict_json(value) for value in [parent_raw, worker_raw]]
        job.require(case['exit_code'] == 1 and case['published_files'] == {} and case['output_exists'] is False
            and parent['complete'] is False and parent['owned_directory_removed'] is True
            and worker['owned_directory_removed'] is True and worker['publication_directory_removed'] is True
            and worker['references_before'] == worker['references_after']
            and worker.get('original_sources_before') == worker.get('original_sources_after'),
            'Rejected input cannot publish a C++ SDK or leave owned output/reference mutations')
        if case['kind'] == 'malformed_xml':
            steps = [step for step in worker['steps'] if step['label'] == 'original_generate']
            job.require(worker['complete'] is False and worker['outcome'] == 'job_failure'
                and worker['diagnostic']['code'] == 'REFERENCE_GENERATION_FAILURE'
                and len(steps) == 1 and steps[0]['exit_code'] == 1
                and 'org.xml.sax.SAXParseException' in steps[0]['stderr'],
                'Retain the actual original XML parser failure before compiler observation')
            values.append(dict(kind=case['kind'], stage='original_parser', cpp_sdk_published=False))
        else:
            steps = [step for step in worker['steps'] if step['label'] == 'original_compile']
            job.require(worker['complete'] is True and worker['outcome'] == 'compiler_refusal'
                and len(steps) == 1 and steps[0]['exit_code'] != 0, 'Retain an actual compiler refusal, not a runtime oracle')
            errors = job.compiler_errors(steps[0]['stdout'], worker['original_package_id'])
            codes = ['E0592', 'E0592'] if case['kind'] == 'candidate_name_collision' else ['E0425']
            job.require([error['code'] for error in errors] == codes, 'Keep complete original source failure membership')
            values.append(dict(kind=case['kind'], stage='original_compiler', errors=errors, cpp_sdk_published=False))
    return values
