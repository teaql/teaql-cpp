"""Preserve all current operand declarations and exact historical input ancestry."""
import gzip
import json

from constant_id_oracle import WORKER_SHA256
from run_generator_compiler import ROOT, BASE, load_worker

CORPUS = ROOT / 'tests/parity/sample_operands_corpus_8_2_0.json'
CORPUS_SHA256 = '72574739ad6f8479fec5c0b1f73135cde1d5b5a89e6ca3af078b436e44008820'
KINDS = ['bool_required', 'bool_optional', 'json_text_required', 'json_text_optional',
         'json_numeric_required', 'json_numeric_optional', 'cross_required', 'cross_optional']
ORIGINALS = {
    'bool_required': '4495d7a6b78c8a3829d90d85065f25cb93bb8ef075d081e9b37eab3a730c506e',
    'bool_optional': '37be36dddbc8106168788d00169659cdfb74d4c235ab530afc9bb62afbebcfa8',
    'json_text_required': 'e4cc6903911befc0a9d13f5c141319d94338be21695b60fc58e60c7718276036',
    'json_text_optional': 'f672e00e13c264be219a61ebc7f2b005a17021dffda75bc0a8d15f60f63bf192',
    'json_numeric_required': '677a8c387e245f08d92d9757bf214d1f2492f4266d5c49340fc5b5f5f594ea14',
    'json_numeric_optional': 'bd2de857e0c8908cdf932a4dbb786738ddcd99e5fb2c659e56a349f07c8010b7',
    'cross_required': '5aec3e3c26dc9b5777bafc6a33417a73fab1f041562bfcacf917133a199747bb',
    'cross_optional': 'f89ada83cc7ab041b18a1cef3a1e212ba6834640065f1b429fbbce3be3859d79',
}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def corpus_values(data):
    job = load_worker()
    job.require(type(data) is dict and set(data) == {'schema', 'historical_expected_results_used', 'models'}
        and data['schema'] == 'teaql.cpp.sample_operands_cases.v1'
        and data['historical_expected_results_used'] is False
        and type(data['models']) is list and len(data['models']) == 8
        and [row['kind'] for row in data['models']] == KINDS,
        'Keep every complete operand model without importing historical parsed results')
    expected = []
    for family, count in [('bool', 2), ('json', 4), ('cross', 2)]:
        historical = ROOT / f'tests/parity/sample_operand_{family}_models_5_0_6.json.gz'
        raw = historical.read_bytes()
        archive = job.strict_json(gzip.decompress(raw))
        job.require(len(archive['cases']) == count, 'Preserve all authentic operand declarations')
        for index, row in enumerate(archive['cases']):
            kind = row['name'].removeprefix('sample_operand_')
            namespace = 'cpp_sample_operands_' + kind + '_8_2_0'
            path = ROOT / 'tests/migration_8_2_0/models/sample_operands' / (kind + '.xml')
            job.require(row['input'] == '17' and row['model'].count('{namespace}') == 1
                and row['model'].count('<root ') == 1 and path.is_file() and not path.is_symlink(),
                'Retain authentic input and a complete current model file')
            model = row['model'].replace('{namespace}', namespace)
            model = model.replace('<root ',
                '<root teaql_rs_version="8.2.0" teaql_rs_generated_symbols="true" ', 1) + '\n'
            job.require(path.read_text() == model,
                'Preserve all recipe flags, optional markers, inherited children and audit settings')
            expected.append(dict(kind=kind, historical_input_artifact=str(historical.relative_to(ROOT)),
                historical_input_sha256=job.sha(raw), historical_case_index=index,
                historical_model_name=row['name'], historical_model=row['model'], input=row['input'],
                model=str(path.relative_to(ROOT)), model_sha256=job.sha(path.read_bytes()), namespace=namespace))
    job.require(canonical(data['models']) == canonical(expected),
                'Bind every current model to its exact archived declaration, input and ordinal')
    return data['models']


def fixtures():
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Keep the complete current eight-model operand manifest')
    return raw, corpus_values(job.strict_json(raw))


def compiler_artifacts(record):
    job = load_worker()
    artifacts = record['observer_artifacts']
    job.require(type(artifacts) is dict and len(artifacts) == 3
        and artifacts == record['configuration_artifacts'] == record['scalar_artifacts']
            == record['native_artifacts'], 'Bind the actual three-artifact source-admission observer mode')
    for label in ['observer_compile', 'configuration_observer_compile', 'scalar_observer_compile',
                  'native_metadata_observer_compile']:
        steps = [step for step in record['steps'] if step['label'] == label]
        job.require(len(steps) == 1 and steps[0]['exit_code'] == 0,
                    'Require terminal source-admission observer compilation')
        command = steps[0]['command']
        selected = [command[index + 1].split('=', 1) for index, word in enumerate(command) if word == '--extern']
        job.require(len(selected) == 3 and {name for name, path in selected} == {'domain', 'teaql_core', 'serde_json'}
            and {path for name, path in selected} == set(artifacts),
            'Keep the same actual original artifacts in all four source-admission phases')


def source_record(record, kind):
    job = load_worker()
    job.require(kind in ORIGINALS, 'Require a declared complete current operand model')
    model = next(row for row in fixtures()[1] if row['kind'] == kind)
    raw = (BASE / f'm6_sample_operands_{kind}_original_worker.json').read_bytes()
    job.require(job.sha(raw) == ORIGINALS[kind] and canonical(record) == canonical(job.strict_json(raw)),
                'Preserve every complete actual current compiler disposition and diagnostic')
    job.require(record['worker_sha256'] == WORKER_SHA256 and record['model_sha256'] == model['model_sha256']
        and record['complete'] is True and record['owned_directory_removed'] is True
        and record['publication_directory_removed'] is True
        and record['references_before'] == record['references_after'] and bool(record['references_before'])
        and record['original_sources_before'] == record['original_sources_after']
        and bool(record['original_sources_before']), 'Keep locked sources, exact model and actual completed cleanup')
    parent = job.strict_json((BASE / f'm6_sample_operands_{kind}_original.json').read_bytes())
    job.require(parent['worker_receipt_sha256'] == job.sha(raw) and parent['owned_directory_removed'] is True
        and parent['model_sha256'] == model['model_sha256'], 'Keep the actual terminal generation wrapper')
    compiled = [(step['label'], step['exit_code']) for step in record['steps'] if step['label'] == 'original_compile']
    if kind.startswith('cross_'):
        expected = [dict(code='RUST_COMPILER_ERROR', message='mismatched closing delimiter: `}`')]
        job.require(record['outcome'] == 'compiler_refusal' and record['compiler_errors'] == expected
            and compiled == [('original_compile', 101)] and 'cpp_sources' not in record
            and parent['complete'] is False and parent.get('generated_sources', {}) == {}
            and not (BASE / f'm6_sample_operands_{kind}_cpp').exists(),
            'Keep the two genuine original checker syntax refusals before C++ publication')
        return dict(kind=kind, stage='original_compiler_refusal', compiler_errors=record['compiler_errors'],
                    cpp_sources_emitted=False, runtime_acceptance=False)
    job.require(record['outcome'] == 'resolved' and compiled == [('original_compile', 0)]
        and parent['complete'] is True
        and parent['generated_sources'] == record['cpp_sources']
            == job.file_manifest(BASE / f'm6_sample_operands_{kind}_cpp'),
        'Keep six complete original builds and their sealed unchanged C++ emissions')
    compiler_artifacts(record)
    job.require([entity['type'] for entity in record['scalar_types']] == ['Platform', 'Item', 'Child']
        and record['native_metadata']['models'] == [['Child', 'Item', 'Platform']],
        'Retain the authentic inherited child in every source-admitted model')
    return dict(kind=kind, stage='original_sdk_compiled', scalar_types=record['scalar_types'],
        configuration=record['configuration'], native_metadata=record['native_metadata'],
        cpp_sources_emitted=True, cpp_compilation_qualified=False, runtime_acceptance=False)


def source_dispositions():
    job = load_worker()
    return [source_record(job.strict_json((BASE / f'm6_sample_operands_{kind}_original_worker.json').read_bytes()), kind)
            for kind in KINDS]
