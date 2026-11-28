"""Admit complete current constant scalar/catalog and governance observations."""
import gzip
import json
import re

from constant_id_oracle import compiler_inputs
from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

CORPUS = ROOT / 'tests/parity/constant_variants_governance_corpus_8_2_0.json'
CORPUS_SHA256 = '531071f2937d750c3eaf8117338820344e753d13cc8095fd01aed5c8d943e5d5'
KINDS = ['numeric', 'catalog']
ORIGINALS = {
    'numeric': 'fd3dc0bd76fa4510b36118492a17fe595aee3d067dc1d8376809afbf90cbb07b',
    'catalog': '066e083bac8818abbc3cacabce254fff908d51d4c1cd63e62244a16cc58c67bf',
}
LEGACY_ORIGINALS = {
    'numeric': '3ab89257c720a15129e29f054750070ff343259b5493114d7c8192b1b9c1778e',
    'catalog': '756b75d8588146537d0ea7d264c7a9b88f6921751dbdab7c093949611b195e55',
}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def fixtures(kind):
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Preserve the complete constant variants/governance corpus')
    data = job.strict_json(raw)
    job.require(data['schema'] == 'teaql.cpp.constant_variants_governance_cases.v1'
        and data['historical_expected_results_used'] is False
        and [model['kind'] for model in data['models']] == KINDS
        and [group['family'] for group in data['groups']] == ['variants', 'governance'],
        'Keep both actual models and both complete historical stimulus families')
    cases = []
    for group, count in zip(data['groups'], [36, 960]):
        previous = ROOT / group['historical_input_artifact']
        job.require(job.sha(previous.read_bytes()) == group['historical_input_sha256']
            and group['count'] == count, 'Preserve exact retained inputs without old expected values')
        original = job.strict_json(gzip.decompress(previous.read_bytes()))['cases']
        job.require(len(original) == count, 'Keep all historical cases')
        cases.extend(dict(id=f"{group['family']}/{index:03d}", family=group['family'],
            kind=row['input']['fixture'], input=row['input']) for index, row in enumerate(original))
    job.require(len(cases) == 996 and sum(case['input']['rounds'] for case in cases) == 1512
        and canonical(cases) == canonical(data['cases']),
        'Preserve every factory, state, round, policy mode and audit-failure stimulus')
    for model in data['models']:
        before, after = [ROOT / model[name] for name in ['source_model', 'model']]
        job.require(job.sha(before.read_bytes()) == model['source_model_sha256']
            and job.sha(after.read_bytes()) == model['model_sha256'], 'Bind both exact authentic model declarations')
        pattern = r'(<root\b[^>]*\bname=")[^"]+("[^>]*>)'
        job.require(len(list(re.finditer(pattern, before.read_text()))) == 1, 'Require one authentic root declaration')
        expected = re.sub(pattern, lambda match: match.group(1)
            + 'cpp_constant_variants_' + model['kind'] + '_8_2_0' + match.group(2), before.read_text(), count=1)
        expected = expected.replace('<root ', '<root teaql_rs_version="8.2.0" teaql_rs_generated_symbols="true" ', 1)
        job.require(after.read_text() == expected, 'Preserve every scalar, optional, date and relation declaration')
    selected = [case for case in cases if case['kind'] == kind]
    job.require(len(selected) == 498 and sum(case['input']['rounds'] for case in selected) == 756,
                'Require the complete selected model with both input families')
    return raw, selected


def snapshot(value, kind):
    job = load_worker()
    tables = {'platform_data', 'priority_data', 'label_data'} if kind == 'numeric' else {'platform_data', 'category_data'}
    job.require(type(value) is dict and set(value) == tables | {'ids'}
        and all(type(value[name]) is list and all(type(row) is dict for row in value[name]) for name in tables)
        and type(value['ids']) is list and all(type(row) is list and len(row) == 2
            and type(row[0]) is str and type(row[1]) is int for row in value['ids']),
        'Retain complete physical tables, NULL/scalar values and exact ID-space levels')


def observation_values(values, raw, cases, kind):
    job = load_worker()
    job.require(type(values) is dict and set(values) == {'input', 'kind', 'cases'}
        and values['input'] == raw.decode() and values['kind'] == kind
        and type(values['cases']) is list and len(values['cases']) == len(cases) == 498,
        'Keep every complete current constant variant/governance outcome')
    for observed, case in zip(values['cases'], cases):
        job.require(set(observed) == {'id', 'value'} and observed['id'] == case['id'],
                    'Preserve complete original case identity and order')
        value = observed['value']
        if set(value) == {'warmup_error'}:
            job.require(type(value['warmup_error']) is str and value['warmup_error'],
                        'Keep a complete actual warmup failure instead of simulated runtime acceptance')
            continue
        governed = 'governance' in case['input']
        job.require(set(value) == ({'rounds', 'after_close', 'events', 'plans'} if governed else {'rounds', 'after_close'})
            and type(value['rounds']) is list and len(value['rounds']) == case['input']['rounds'],
            'Preserve every repeated call and actual Context-close observation')
        snapshot(value['after_close'], kind)
        for round_value in value['rounds']:
            job.require(set(round_value) == {'before', 'after', 'error', 'root'}
                and (round_value['error'] is None or type(round_value['error']) is str)
                and (round_value['root'] is None or type(round_value['root']) is int),
                'Keep full schema errors, trusted roots and physical before/after state')
            snapshot(round_value['before'], kind)
            snapshot(round_value['after'], kind)
        if governed:
            job.require(type(value['events']) is list and type(value['plans']) is list
                and all(type(plan) is str for plan in value['plans']), 'Retain ordered policy plans and audit payloads')
            for event in value['events']:
                job.require(set(event) == {'kind', 'entity', 'id', 'fields', 'trace', 'governance', 'bootstrap'}
                    and type(event['fields']) is list, 'Keep every retained safe-audit field and governance projection')
                for field in event['fields']:
                    job.require(set(field) == {'name', 'value', 'masked', 'truncated', 'raw_length', 'output_length', 'mask_reason', 'truncate_reason'},
                                'Keep complete field privacy/value diagnostics')
    return values


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    kind = values['kind']
    job.require(kind in ORIGINALS, 'Require a complete actually executed current original model')
    raw = (BASE / f'm6_constant_variants_governance_{kind}_original_worker.json').read_bytes()
    job.require(job.sha(raw) == ORIGINALS[kind]
        and canonical(oracle) == canonical(job.strict_json(raw)), 'Retain the complete exact original compiler/runtime receipt')
    compiler_inputs(oracle)
    corpus, cases = fixtures(kind)
    return observation_values(values, corpus, cases, kind)


def legacy_source_transition(source):
    job = load_worker()
    raw = (ROOT / 'tests/parity/constant_variants_governance_8_2_0_original.rs').read_bytes()
    needle = b'        self.plans.lock().unwrap().push(format!("{plan:?}"));'
    addition = (b'        // Explicit readonly compatibility view, as in the qualified M4 observer.\n'
        b'        for operation in &plan.operations { let _=operation.changed_values.iter().count(); }\n')
    job.require(raw.count(needle) == 1 and source == raw.replace(needle, addition + needle),
                'Allow only the explicit public readonly-view operation before full Debug')


def legacy_observations(oracle, reference, source):
    job = load_worker()
    legacy_source_transition(source)
    values = validate_binding(oracle, reference, source)['observation']
    kind = values['kind']
    job.require(kind in LEGACY_ORIGINALS, 'Require an actually executed current readonly-view original')
    path = BASE / f'm6_constant_variants_governance_{kind}_legacy_view_original_worker.json'
    raw = path.read_bytes()
    job.require(job.sha(raw) == LEGACY_ORIGINALS[kind]
        and canonical(oracle) == canonical(job.strict_json(raw)),
        'Preserve the complete readonly-view compiler/runtime evidence')
    compiler_inputs(oracle)
    original = job.strict_json((BASE / f'm6_constant_variants_governance_{kind}_original_worker.json').read_bytes())
    original_values = observations(original, original,
        (ROOT / 'tests/parity/constant_variants_governance_8_2_0_original.rs').read_bytes())
    for key in ['model_sha256', 'references_after', 'original_sources_before',
                'original_sources_after', 'configuration', 'native_metadata', 'scalar_types']:
        job.require(canonical(oracle[key]) == canonical(original[key]),
                    'Readonly observation cannot change SDKs, reference configuration or compiled model facts')
    generation_identity(oracle, original, kind)
    job.require(canonical(values) == canonical(original_values),
                'The explicit original readonly view must preserve every complete default-original outcome')
    corpus, cases = fixtures(kind)
    return observation_values(values, corpus, cases, kind)


def generation_identity(oracle, original, kind):
    job = load_worker()
    metadata = {'context-markers.json', 'lib/RUST_CONFIGURATION.json', 'lib/generated_sources.json'}
    before, after = original['cpp_sources'], oracle['cpp_sources']
    job.require(set(before) == set(after)
        and all(after[path] == digest for path, digest in before.items() if path not in metadata),
        'Keep every generated implementation and guidance byte identical')
    configurations, markers, manifests = [], [], []
    for record, suffix in [(original, ''), (oracle, '_legacy_view')]:
        directory = BASE / f'm6_constant_variants_governance_{kind}{suffix}_cpp'
        job.require(record['cpp_sources'] == job.file_manifest(directory),
                    'Keep each independently sealed generated publication exact')
        configurations.append(job.strict_json((directory / 'lib/RUST_CONFIGURATION.json').read_bytes()))
        markers.append(job.strict_json((directory / 'context-markers.json').read_bytes()))
        manifest = job.strict_json((directory / 'lib/generated_sources.json').read_bytes())
        job.require(manifest['files']['RUST_CONFIGURATION.json'] == record['cpp_sources']['lib/RUST_CONFIGURATION.json'],
                    'Bind compiler provenance through each actual source manifest')
        manifests.append(manifest)
    job.require(canonical(markers[0]) == canonical(markers[1]),
                'Retain exact marker contents across JSON object ordering')
    artifact_keys = {'compiler_environment_sha256', 'mir_sha256', 'configuration_artifacts_sha256',
                     'scalar_artifacts_sha256', 'native_artifacts_sha256', 'resolution_sha256',
                     'configuration_resolution_sha256'}
    job.require(set(configurations[0]) == set(configurations[1])
        and all(configurations[0][key] == configurations[1][key]
                for key in configurations[0] if key not in artifact_keys)
        and all(type(config[key]) is str and re.fullmatch('[0-9a-f]{64}', config[key])
                for config in configurations for key in artifact_keys),
        'Only exact independently sealed compiler artifact/environment identities may differ')
    for manifest in manifests:
        manifest['files'] = {key: value for key, value in manifest['files'].items()
                             if key != 'RUST_CONFIGURATION.json'}
    job.require(canonical(manifests[0]) == canonical(manifests[1]),
                'Only the bound compiler provenance receipt may change in source inventories')
