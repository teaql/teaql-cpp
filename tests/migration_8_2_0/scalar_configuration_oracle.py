"""Bind complete builtin scalar observations to the unchanged locked originals."""
import copy
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker
from build_scalar_configuration_corpus import build

CORPUS = ROOT / 'tests/parity/scalar_configuration_corpus_8_2_0.json'
CORPUS_SHA256 = '7cdd2abbc4a7c94f93214de245fcf90c102b3e8e7a5e895c1faf4043407116c2'
ORIGINALS = {
    '3e70adbe86abc159fe1754fe1239d175b8d335a360bf634cda62686ffead1465': (
        BASE / 'm6_scalar_configuration_builtin_shared_original_worker.json',
        '5e3923058b6c697d2bbeb70dfa0bd97c96c7d5ffa11ed8979a017290424d95f7'),
    '3a578abfe5e7882d7a8b0efb6e6cd69d3bfd2b6d2dbfde216e5d9f8c3f7dcf2a': (
        BASE / 'm6_scalar_configuration_builtin_entity_original_worker.json',
        '5732e197e624c12fd967bfd9702b795ae3b6f47d31eade156cc417c2d4321dc9'),
}
QUERY_IDS = [entity + '/' + mode for entity in ['scalar', 'tenant']
             for mode in ['default', 'self', 'all', 'children', 'any']]
NATIVE_METHODS = {
    **{name: ('select_tenant', 'selectTenant') for name in
       ['scalar/all', 'scalar/children', 'scalar/any']},
    **{name: ('select_scalar_probe_list', 'selectScalarProbeList') for name in
       ['tenant/children', 'tenant/any']},
}


def canonical(value):
    return json.dumps(value, sort_keys=True, ensure_ascii=False,
                      allow_nan=False, separators=(',', ':'))


def validate_values(values, corpus):
    job = load_worker()
    fixtures = job.strict_json(corpus)
    job.require(canonical(fixtures) == canonical(build())
        and fixtures['schema'] == 'teaql.cpp.scalar_configuration_cases.v1'
        and len(fixtures['cases']) == 140,
        'Keep the complete source-neutral builtin scalar fixture')
    job.require(type(values) is dict and set(values) == {'input', 'cases', 'queries'}
        and values['input'] == corpus.decode('utf-8') and type(values['cases']) is list
        and [row['id'] for row in values['cases']] == [row['id'] for row in fixtures['cases']],
        'Keep every scalar record and the exact input bytes')
    for row in values['cases']:
        job.require(type(row) is dict and set(row) == {'id', 'result'}, 'Keep complete scalar rows')
        result = row['result']
        job.require(type(result) is dict and set(result) == {'ok', 'phase', 'value', 'text', 'wire', 'human'}
            and type(result['ok']) is bool and result['phase'] in ['decode', 'encode', 'roundtrip'],
            'Keep the typed codec outcome and exact structured/rendered errors')
        if result['ok']:
            job.require(result['phase'] == 'roundtrip' and type(result['text']) is str
                and result['wire'] is None and result['human'] is None
                and canonical(job.strict_json(result['text'])) == canonical(result['value']),
                'Preserve both serialized bytes and their complete typed JSON value')
        else:
            job.require(result['phase'] != 'roundtrip' and result['value'] is None
                and result['text'] is None and type(result['wire']) is dict
                and type(result['human']) is str and bool(result['human']),
                'Keep the complete failure, without substituting an empty result')
    job.require(type(values['queries']) is list
        and [row['id'] for row in values['queries']] == QUERY_IDS
        and all(type(row) is dict and set(row) == {'id', 'selection'}
                and type(row['selection']) is str and bool(row['selection']) for row in values['queries']),
        'Keep all ten complete original QuerySelection Debug observations')


def observations(oracle, source):
    job = load_worker()
    job.require(type(oracle) is dict and oracle.get('model_sha256') in ORIGINALS,
                'Use one of the two admitted builtin original models')
    path, checksum = ORIGINALS[oracle['model_sha256']]
    sealed = path.read_bytes()
    job.require(job.sha(sealed) == checksum
        and canonical(oracle) == canonical(job.strict_json(sealed)),
        'Keep the entire measured original worker record unchanged')
    values = validate_binding(oracle, oracle, source)['observation']
    corpus = CORPUS.read_bytes()
    job.require(job.sha(corpus) == CORPUS_SHA256, 'Keep the exact scalar corpus bytes')
    validate_values(values, corpus)
    return values


def cpp_observations(values):
    """Adapt only the five recorded application-facing relation method spellings."""
    job = load_worker()
    validate_values(values, CORPUS.read_bytes())
    result = copy.deepcopy(values)
    for row in result['queries']:
        if row['id'] in NATIVE_METHODS:
            rust, cpp = NATIVE_METHODS[row['id']]
            before, after = ['method: Some("' + method + '")' for method in [rust, cpp]]
            job.require(row['selection'].count(before) == 1 and after not in row['selection'],
                        'Require the exact original method occurrence before adapting its spelling')
            row['selection'] = row['selection'].replace(before, after)
    return result


READS_ORIGINAL = BASE / 'm6_scalar_configuration_reads_original_worker.json'
READS_SHA256 = '6c9a2d364f5e27987a7303d1169b68c5be08082f14f3ff160bad015f88e95d46'


def validate_reads(values, corpus):
    job = load_worker()
    fixtures = job.strict_json(corpus)
    job.require(job.sha(corpus) == CORPUS_SHA256 and canonical(fixtures) == canonical(build()),
                'Keep the identical scalar inputs for E and finalized Checker observations')
    job.require(type(values) is dict and set(values) == {'input', 'managed', 'cases'}
        and values['input'] == corpus.decode('utf-8')
        and values['managed'] == ['unique_text', 'optional_unique_text', 'created_at', 'updated_at']
        and type(values['cases']) is list
        and [row['id'] for row in values['cases']] == [row['id'] for row in fixtures['cases']],
        'Keep every E/Checker case, managed field and exact input')
    for row in values['cases']:
        job.require(type(row) is dict
            and set(row) == {'id', 'ok', 'error', 'loaded', 'read', 'values', 'findings'}
            and type(row['ok']) is bool and type(row['findings']) is list,
            'Keep the complete typed scalar read and finalized Checker result')
        if row['ok']:
            read = row['read']
            job.require(row['error'] is None and type(row['loaded']) is bool
                and type(row['values']) is dict and type(read) is dict
                and set(read) == {'ok', 'value', 'wire', 'human'} and type(read['ok']) is bool,
                'Keep loaded state, actual generated values and complete E evaluation')
            if read['ok']:
                job.require(read['wire'] is None and read['human'] is None,
                            'Successful E reads retain explicit NULL without an invented error')
            else:
                job.require(read['value'] is None and type(read['wire']) is dict
                    and type(read['human']) is str and bool(read['human']),
                    'Retain complete NotLoaded diagnostics')
        else:
            job.require(row['loaded'] is None and row['read'] is None and row['values'] is None
                and row['findings'] == [] and type(row['error']) is dict
                and set(row['error']) == {'wire', 'human'} and type(row['error']['wire']) is dict
                and type(row['error']['human']) is str,
                'A decode failure must not manufacture E reads or Checker findings')
        for finding in row['findings']:
            job.require(type(finding) is dict and set(finding) == {'entityType', 'inputValue',
                'instancePath', 'location', 'message', 'ruleId', 'sourceInstancePath', 'systemValue'},
                'Keep all structured bound finding fields')
    job.require(sum(row['ok'] for row in values['cases']) == 98
        and sum(len(row['findings']) for row in values['cases']) == 12,
        'Retain all 98 admitted reads, 42 decode failures and twelve original bound findings')


def reads_observations(oracle, source):
    job = load_worker()
    sealed = READS_ORIGINAL.read_bytes()
    job.require(job.sha(sealed) == READS_SHA256
        and canonical(oracle) == canonical(job.strict_json(sealed)),
        'Keep the complete actual original E/Checker compiler record')
    values = validate_binding(oracle, oracle, source)['observation']
    validate_reads(values, CORPUS.read_bytes())
    return values


def cpp_reads_observations(values):
    from build_scalar_configuration_corpus import camel
    job = load_worker()
    fixtures = job.strict_json(CORPUS.read_bytes())
    validate_reads(values, CORPUS.read_bytes())
    result = copy.deepcopy(values)
    for row, fixture in zip(result['cases'], fixtures['cases']):
        if not row['ok'] or row['read']['ok']:
            continue
        read = row['read']
        before_getter = 'get_' + fixture['field'] + '()'
        after_getter = camel('get_' + fixture['field']) + '()'
        spellings = [('E::scalar_probe(', 'E::scalarProbe('),
                     (before_getter, after_getter), ('try_eval()', 'tryEval()')]
        for target, key in [(read, 'human'), (read['wire'], 'originalExpression'),
                            (read['wire'], 'expressionWithBrokenPoint')]:
            for before, after in spellings:
                job.require(target[key].count(before) == 1 and after not in target[key],
                            'Require each exact E call before adapting only its native spelling')
                target[key] = target[key].replace(before, after)
    return result
