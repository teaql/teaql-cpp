"""Complete generated builtin SQLite observations, with native E spellings only."""
import copy
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker
from derive_scalar_sqlite_admitted import derive

ORIGINAL = BASE / 'm6_scalar_sqlite_admitted_original_worker.json'
ORIGINAL_SHA256 = '342d6364f84fe160694c5cd8991bf1a5128c26c46a9473d41e9e4a66529e3d92'
CORPUS = ROOT / 'tests/parity/scalar_sqlite_admitted_corpus_8_2_0.json'
CORPUS_SHA256 = 'e954c2a12999756481137d6d0441b84c3919483e9208bbe478616c1bdba856c2'
RAW_CORPUS = ROOT / 'tests/parity/scalar_sqlite_corpus_8_2_0.json'
RAW_CORPUS_SHA256 = '6e932d748892b6d726ed207118c71286962144fdf383554a0c7e8ef9c79e7400'
ERROR_CASES = {field + '/projection' for field in ['decimal_value', 'optional_decimal_value',
               'json_value', 'optional_json_value', 'date_value', 'optional_date_value']}


def canonical(value):
    return json.dumps(value, sort_keys=True, ensure_ascii=False, allow_nan=False, separators=(',', ':'))


def inputs():
    job = load_worker()
    raw, current = RAW_CORPUS.read_bytes(), CORPUS.read_bytes()
    job.require(job.sha(raw) == RAW_CORPUS_SHA256 and job.sha(current) == CORPUS_SHA256,
                'Preserve both proposed and admitted scalar SQLite inputs')
    failure = job.strict_json((BASE / 'm6_scalar_sqlite_original_worker.json').read_bytes())
    expected, unavailable, aliases = derive(job.strict_json(raw), failure)
    data = job.strict_json(current)
    admission = job.strict_json((BASE / 'm6_scalar_sqlite_admission.json').read_bytes())
    job.require(canonical(data) == canonical(expected) and len(data['cases']) == 61
        and admission['raw_input_sha256'] == job.sha(raw)
        and admission['admitted_input_sha256'] == job.sha(current)
        and admission['failed_worker_sha256'] == job.sha(
            (BASE / 'm6_scalar_sqlite_original_worker.json').read_bytes())
        and admission['unavailable_methods'] == unavailable
        and admission['rust_null_spelling_corrections'] == aliases
        and admission['raw_inputs'] == 67 and admission['admitted_inputs'] == 61
        and admission['source_boundary_inputs'] == 6 and admission['expected_results_invented'] is False
        and admission['whole_goal_complete'] is False,
        'Keep every supported request and the exact original API admission boundary')
    return current, data


def validate_values(values, corpus, fixtures):
    job = load_worker()
    job.require(type(values) is dict and set(values) == {'input', 'cases'}
        and values['input'] == corpus.decode('utf-8') and type(values['cases']) is list
        and [row['id'] for row in values['cases']] == [row['id'] for row in fixtures['cases']],
        'Retain the exact input and every complete scalar SQLite observation')
    for row in values['cases']:
        job.require(type(row) is dict and set(row) == {'id', 'rows', 'error', 'logs', 'metadata', 'readStatements'}
            and type(row['rows']) is list and type(row['logs']) is list and type(row['metadata']) is list
            and type(row['readStatements']) is int and row['readStatements'] == 0,
            'Keep physical statements, outcomes and explicit no-implicit-SQL evidence')
        if row['id'] in ERROR_CASES:
            job.require(type(row['error']) is str and bool(row['error']) and row['rows'] == [],
                        'Preserve actual original Decimal/JSON/Date row-conversion refusals')
        else:
            job.require(row['error'] is None, 'Do not invent another original field failure')
        job.require(len(row['logs']) == len(row['metadata']) == 1,
                    'Retain the actual statement and metadata callback for each request')
        for entry in row['logs']:
            job.require(type(entry) is dict and set(entry) == {'sql', 'comment', 'purpose', 'params'}
                and type(entry['sql']) is str and bool(entry['sql'])
                and entry['comment'] == 'Read configured scalar fields'
                and entry['purpose'] == 'Verify generated SQLite projections and field predicates'
                and type(entry['params']) is list and all(type(value) is str for value in entry['params']),
                'Keep complete parameterized SQL, typed bindings and intent')
        for entry in row['metadata']:
            job.require(type(entry) is dict and set(entry) == {'backend', 'sql'}
                and entry['backend'] == 'sqlite' and entry['sql'] == row['logs'][0]['sql'],
                'Observe the actual SQLite execution independently of the diagnostic collector')
        for entity in row['rows']:
            job.require(type(entity) is dict and set(entity) == {'id', 'version', 'loaded', 'read', 'json', 'values'}
                and type(entity['id']) is int and type(entity['version']) is int
                and type(entity['loaded']) is bool and type(entity['values']) is dict,
                'Keep typed identities, load state and every generated row value')
            read, encoded = entity['read'], entity['json']
            job.require(type(read) is dict and set(read) == {'ok', 'value', 'wire', 'human'}
                and type(read['ok']) is bool and type(encoded) is dict
                and set(encoded) == {'ok', 'value', 'text', 'wire', 'human'} and type(encoded['ok']) is bool,
                'Keep complete typed E evaluation and model JSON outcomes')
            if read['ok']:
                job.require(read['wire'] is None and read['human'] is None, 'Keep actual NULL distinct from E errors')
            else:
                job.require(read['value'] is None and type(read['wire']) is dict and type(read['human']) is str,
                            'Keep complete NotLoaded diagnostics')
            if encoded['ok']:
                job.require(type(encoded['text']) is str and encoded['wire'] is None and encoded['human'] is None
                    and canonical(job.strict_json(encoded['text'])) == canonical(encoded['value']),
                    'Keep serialized JSON bytes and the complete typed value')
            else:
                job.require(encoded['text'] is None and encoded['value'] is None
                    and type(encoded['wire']) is dict and type(encoded['human']) is str,
                    'Retain complete model JSON failures')
    job.require(sum(len(row['rows']) for row in values['cases']) == 118,
                'Retain all 118 actually loaded rows, not a success-only subset')


def observations(oracle, source):
    job = load_worker()
    sealed = ORIGINAL.read_bytes()
    job.require(job.sha(sealed) == ORIGINAL_SHA256
        and canonical(oracle) == canonical(job.strict_json(sealed)),
        'Keep the complete unchanged locked-original SQLite execution')
    values = validate_binding(oracle, oracle, source)['observation']
    corpus, fixtures = inputs()
    validate_values(values, corpus, fixtures)
    return values


def cpp_observations(values):
    job = load_worker()
    corpus, fixtures = inputs()
    validate_values(values, corpus, fixtures)
    result = copy.deepcopy(values)
    for row in result['cases']:
        for entity in row['rows']:
            read = entity['read']
            if read['ok']:
                continue
            job.require(row['id'] == 'minimal', 'Only the actual minimal projection omits its target')
            for target, key in [(read, 'human'), (read['wire'], 'originalExpression'),
                                (read['wire'], 'expressionWithBrokenPoint')]:
                for before, after in [('E::scalar_probe(', 'E::scalarProbe('),
                                      ('get_plain_text()', 'getPlainText()'), ('try_eval()', 'tryEval()')]:
                    job.require(target[key].count(before) == 1 and after not in target[key],
                                'Require each exact native E spelling before adaptation')
                    target[key] = target[key].replace(before, after)
    return result
