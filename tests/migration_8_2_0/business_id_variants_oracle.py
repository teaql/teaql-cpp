"""Admit complete current Business-ID value, Checker and E observations."""
import copy
import gzip
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker

ORIGINAL = BASE / 'm6_business_id_variants_original_worker.json'
ORIGINAL_SHA256 = 'f5212d80a3b5a52e236dd41151f35de291562a3704f8ddd9bc8fe658d7baaae7'
CORPUS = ROOT / 'tests/parity/business_id_variants_corpus_8_2_0.json'
CORPUS_SHA256 = '1f3e0c8d534cf3304e9308357a6c98bf02a5a4deb8e60d242f3de9047be956e7'
RESOURCE_MESSAGES = {
    'missing typed resource: teaql_runtime::business_id::BusinessIdService':
        'missing typed resource: teaql::BusinessIdService',
}
NATIVE_CALLS = {
    'get_receipt_number()': 'getReceiptNumber()',
    'get_ticket_number()': 'getTicketNumber()',
    'or_if_null(<fallback>)': 'orIfNull(<fallback>)',
    'or_else_if_null(<fallback>)': 'orElseIfNull(<fallback>)',
}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def inputs():
    job = load_worker()
    data = CORPUS.read_bytes()
    job.require(job.sha(data) == CORPUS_SHA256, 'Preserve the complete immutable variants corpus')
    corpus = job.strict_json(data)
    job.require(type(corpus) is dict and corpus['schema'] == 'teaql.cpp.business_id_variants_cases.v1',
                'Require the current complete Business-ID input schema')
    for family, name, count in [('typed', 'business_ids', 1044),
                                ('expression', 'expression_business_ids', 96)]:
        path = ROOT / 'tests/parity' / (name + '_5_0_6_cases.json.gz')
        job.require(job.sha(path.read_bytes()) == corpus['historical_inputs_sha256'][str(path.relative_to(ROOT))],
                    'Keep historical input archives exact')
        historical = job.strict_json(gzip.decompress(path.read_bytes()))
        rows = corpus[family]
        job.require(type(rows) is list and len(rows) == count
            and canonical(rows) == canonical([dict(id=f'{family}_{index:04d}', input=row['input'])
                for index, row in enumerate(historical['cases'])]),
            'Preserve every ordered historical input without reusing historical expected results')
    return corpus


def observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete compiler documents and original observer bytes')
    values = validate_binding(oracle, reference, source)['observation']
    raw = ORIGINAL.read_bytes()
    job.require(job.sha(raw) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(raw)),
        'Keep every complete measured original Business-ID observation')
    corpus = inputs()
    job.require(type(values) is dict and set(values) == {'input', 'typed', 'expression'}
        and values['input'] == CORPUS.read_text(), 'Bind the complete exact input text')
    for family in ['typed', 'expression']:
        job.require(type(values[family]) is list
            and [row['id'] for row in values[family]] == [row['id'] for row in corpus[family]]
            and all(type(row) is dict and set(row) == {'id', 'value'} for row in values[family]),
            'Keep every complete ordered current Business-ID case')
    for row in values['typed']:
        result = row['value']
        job.require(type(result) is dict
            and set(result) == {'factory', 'definition', 'value', 'loaded', 'tenant', 'diagnostics'}
            and type(result['loaded']) is bool
            and type(result['diagnostics']) is list and len(result['diagnostics']) == 3,
            'Keep typed definitions, constructors, load state and all diagnostic naming profiles')
    return values


def cpp_observations(oracle, reference, source):
    values = copy.deepcopy(observations(oracle, reference, source))
    for row in values['typed']:
        for profile in row['value']['diagnostics']:
            for finding in profile:
                message = finding.get('message')
                if message in RESOURCE_MESSAGES:
                    finding['message'] = RESOURCE_MESSAGES[message]
    for row in values['expression']:
        result = row['value']
        if 'decode_error' in result:
            continue
        for phase in ['before', 'captured', 'current']:
            for terminal in ['eval', 'unwrap', 'eager', 'lazy']:
                observation = result[phase][terminal]
                if 'panic' in observation:
                    for rust, cpp in NATIVE_CALLS.items():
                        observation['panic'] = observation['panic'].replace(rust, cpp)
    return values


def compare(actual, expected):
    load_worker().require(canonical(actual) == canonical(expected),
        'Keep complete Business-ID values, findings, E outcomes and JSON scalar types exact')
