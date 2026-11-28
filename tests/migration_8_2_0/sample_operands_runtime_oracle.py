"""Bind complete unchanged current operand runtime and typed API observations."""
import json

from constant_id_oracle import compiler_inputs
from generated_query_oracle import validate_binding
from run_generator_compiler import ROOT, BASE, load_worker
import sample_operands_oracle as admission

CORPUS = ROOT / 'tests/parity/sample_operands_runtime_corpus_8_2_0.json'
CORPUS_SHA256 = '85c4d26955ea4691e0f42ea165ddeadd018c09e28215f3fb2277e5e6f019e772'
ORIGINALS = {
    'bool_required': '6e37466be29338c691ad8ebc0956ee5d2718ab9e577efe8343e9b59d3b52d21f',
    'bool_optional': '5c183d026a84b1d25ac67e0ad73c22d3661d6f97549f1e27c40d1d2e7652e1d2',
    'json_text_required': '46e78fa293ca24ccae5e5d3d6cdb70ea7a6c4ab999fb4c97c6a7db12f6334c5f',
    'json_text_optional': '13522018084031d304f07c9384596e30a2b6ec8247b247caef606807432edc06',
    'json_numeric_required': 'a3be5b2aa7ace2aa6b81aa2c4ce59fb59120a898880bbd1c9c810f4f8d2d2d37',
    'json_numeric_optional': 'ad9faf63984fe7000d1495df0a15a01835c32c4aea911e100b3342f4038e7a49',
}
LOG_FIELDS = {'context', 'operation', 'sql', 'params', 'comment', 'purpose', 'audit_reason',
              'trace', 'trace_chain', 'debug_sql', 'pretty_sql', 'result_count', 'result_type',
              'affected_rows', 'summary'}
NATIVE_METHODS = {'get_integer_text': 'getIntegerText', 'get_bool_text': 'getBoolText',
                 'get_decimal_text': 'getDecimalText', 'get_float_text': 'getFloatText',
                 'get_string_text': 'getStringText', 'get_ordinary': 'getOrdinary',
                 'get_secret': 'getSecret', 'try_eval': 'tryEval'}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def declared_cases():
    cases = []
    for kind in admission.KINDS[:6]:
        entries = []
        for module in ['plain', 'checker', 'behavior', 'combined']:
            for root in ['present', 'missing']:
                for seed in [0, 7, 2**64 - 1]:
                    for rounds in [1, 2]:
                        entries.append(dict(module=module, root=root, seed=seed, rounds=rounds,
                            scale='Tiny', fault_model=None, fail_at=None, logging=seed != 0, ids='sqlite_default'))
        for module in ['plain', 'checker', 'behavior', 'combined']:
            entries.append(dict(module=module, root='present', seed=7, rounds=1,
                scale='Small', fault_model=None, fail_at=None, logging=True, ids='sqlite_default'))
            for fail_at in [1, 3]:
                entries.append(dict(module=module, root='present', seed=7, rounds=2,
                    scale='Tiny', fault_model='item', fail_at=fail_at, logging=True, ids='sqlite_default'))
            entries.append(dict(module=module, root='query_error', seed=0, rounds=2,
                scale='Tiny', fault_model=None, fail_at=None, logging=True, ids='sqlite_default'))
        cases.extend(dict(id=f'{kind}/sample/{index:03d}', kind=kind, family='sample', input=value)
                     for index, value in enumerate(entries))
        payloads = ['ascii', 'unicode'] + (['nullable'] if kind != 'bool_required' else [])
        index = 0
        for module in ['plain', 'checker', 'behavior', 'combined']:
            for entity in ['Item', 'Child']:
                for payload in payloads:
                    for fault in [False, True]:
                        cases.append(dict(id=f'{kind}/typed/{index:03d}', kind=kind, family='typed',
                            input=dict(module=module, entity=entity, payload=payload, fault=fault,
                                       logging=True, ids='atomic_1000')))
                        index += 1
    return cases


def fixtures():
    job = load_worker()
    admission.fixtures()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Preserve all current operand runtime stimuli')
    data = job.strict_json(raw)
    job.require(set(data) == {'schema', 'source_manifest', 'source_manifest_sha256',
        'historical_expected_results_used', 'source_admitted_profiles', 'ascii_payload', 'unicode_payload', 'cases'}
        and data['schema'] == 'teaql.cpp.sample_operands_runtime_cases.v1'
        and data['historical_expected_results_used'] is False
        and data['source_manifest'] == str(admission.CORPUS.relative_to(ROOT))
        and data['source_manifest_sha256'] == admission.CORPUS_SHA256
        and data['source_admitted_profiles'] == admission.KINDS[:6]
        and data['ascii_payload'] == 'operand_value_longer_than_seventeen_characters'
        and data['unicode_payload'] == 'edge_é_测试_δεδομένα_値_abcdefghijklmnop'
        and len(data['cases']) == 656 and canonical(data['cases']) == canonical(declared_cases()),
        'Keep complete inherited models, both public ID configurations and all 656 runtime inputs')
    return raw, data['cases']


def physical(value):
    job = load_worker()
    tables = {'platform_data', 'item_data', 'child_data', 'teaql_id_space'}
    job.require(type(value) is dict and set(value) == tables | {'autocommit'}
        and type(value['autocommit']) is bool
        and all(value[name] is None or (type(value[name]) is list
            and all(type(row) is dict for row in value[name])) for name in tables),
        'Keep every actual modeled/root/ID-space column, missing table and transaction state')


def views(value, entity):
    job = load_worker()
    job.require(type(value) is dict and set(value) == {'full', 'minimal'},
                'Retain both actual generated projection modes')
    for projection in value.values():
        job.require(set(projection) == {'error', 'values', 'expressions', 'query_statements', 'e_statements'}
            and (projection['error'] is None or type(projection['error']) is str)
            and type(projection['query_statements']) is int and projection['query_statements'] >= 0
            and type(projection['e_statements']) is int and projection['e_statements'] == 0,
            'Keep every query failure and verify actual E evaluation does not access SQLite')
        if projection['values'] is None:
            job.require(projection['expressions'] is None, 'An absent/failed typed read has no fabricated E result')
            continue
        job.require(type(projection['values']) is dict and type(projection['expressions']) is dict
            and projection['error'] is None and projection['query_statements'] > 0
            and set(projection['expressions']) == {'integer_text', 'bool_text', 'decimal_text',
                'float_text', 'string_text', 'ordinary', 'secret'},
            'Keep every actual loaded value and all six scalar paths plus the inherited child path')
        for name, expression in projection['expressions'].items():
            if name == 'secret' and entity == 'Item':
                job.require(expression is None, 'Do not invent a child-only expression on Item')
                continue
            job.require(set(expression) == {'ok', 'value', 'wire', 'human'} and type(expression['ok']) is bool
                and ((expression['ok'] and expression['wire'] is None and expression['human'] is None)
                    or (not expression['ok'] and expression['value'] is None
                        and type(expression['wire']) is dict and type(expression['human']) is str)),
                'Keep loaded NULL separate from complete actual NotLoaded diagnostics')


def audits(events):
    job = load_worker()
    job.require(type(events) is list, 'Keep the complete ordered safe operand audit sequence')
    for event in events:
        job.require(set(event) == {'kind', 'entity', 'id', 'fields', 'trace'}
            and type(event['kind']) is str and type(event['entity']) is str
            and type(event['fields']) is list and type(event['trace']) is list,
            'Keep actual event identity, field payloads and trace chain')
        for field in event['fields']:
            job.require(set(field) == {'name', 'value', 'masked', 'truncated', 'raw_length',
                'output_length', 'mask_reason', 'truncate_reason'} and type(field['name']) is str
                and type(field['masked']) is bool and type(field['truncated']) is bool
                and all(field[name] is None or (type(field[name]) is int and field[name] >= 0)
                        for name in ['raw_length', 'output_length']),
                'Keep every audit masking/truncation field and exact length type')
        for frame in event['trace']:
            job.require(set(frame) == {'kind', 'entity', 'id', 'comment'},
                        'Retain every full audit trace frame')


def observation_values(values, raw, cases, kind):
    job = load_worker()
    selected = [case for case in cases if case['kind'] == kind]
    job.require(kind in admission.KINDS[:6] and len(selected) == (96 if kind == 'bool_required' else 112)
        and type(values) is dict and set(values) == {'input', 'kind', 'cases'}
        and values['input'] == raw.decode() and values['kind'] == kind
        and type(values['cases']) is list and len(values['cases']) == len(selected),
        'Retain every complete selected source model outcome without dropping failures')
    for observed, case in zip(values['cases'], selected):
        job.require(set(observed) == {'id', 'value'} and observed['id'] == case['id'],
                    'Keep complete source case identity and order')
        value = observed['value']
        job.require(set(value) == {'schema_error', 'schema_stored', 'operations', 'after_close'}
            and (value['schema_error'] is None or type(value['schema_error']) is str)
            and type(value['operations']) is list, 'Retain actual schema failure and post-close state')
        physical(value['schema_stored'])
        physical(value['after_close'])
        count = case['input'].get('rounds', 1) if value['schema_error'] is None else 0
        job.require(len(value['operations']) == count, 'Keep every actual operation invocation')
        for operation in value['operations']:
            job.require(set(operation) == {'before', 'value', 'after', 'audits', 'logs'},
                        'Retain full operation state, errors, audit payloads and SQL entries')
            physical(operation['before'])
            physical(operation['after'])
            audits(operation['audits'])
            job.require(type(operation['logs']) is list
                and all(set(entry) == LOG_FIELDS and type(entry['params']) is list for entry in operation['logs'])
                and (case['input']['logging'] or not operation['logs']),
                'Keep every complete non-clock SQL field and actual disabled-log behavior')
            result = operation['value']
            if case['family'] == 'sample':
                job.require((set(result) == {'error'} and type(result['error']) is str)
                    or (set(result) == {'error', 'generated', 'skipped'} and result['error'] is None
                        and type(result['generated']) is dict and type(result['skipped']) is list),
                    'Keep actual sample reports, skips and failures distinct')
            else:
                job.require(set(result) == {'outcome', 'views'} and set(result['outcome']) == {'ok', 'error', 'id'}
                    and type(result['outcome']['ok']) is bool and type(result['outcome']['id']) is int
                    and 0 < result['outcome']['id'] < 2**64
                    and (result['outcome']['error'] is None or type(result['outcome']['error']) is str),
                    'Keep the actual typed Save identity and complete error')
                views(result['views'], case['input']['entity'])
    return values


def observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    kind = values['kind']
    job.require(kind in ORIGINALS, 'Require an actually executed complete current operand original')
    raw = (BASE / f'm6_sample_operands_{kind}_runtime_schema_original_worker.json').read_bytes()
    job.require(job.sha(raw) == ORIGINALS[kind] and canonical(oracle) == canonical(job.strict_json(raw)),
                'Keep all complete original compiler/runtime results exact')
    compiler_inputs(oracle)
    admitted = job.strict_json((BASE / f'm6_sample_operands_{kind}_original_worker.json').read_bytes())
    admission.source_record(admitted, kind)
    job.require(all(canonical(oracle[name]) == canonical(admitted[name])
                    for name in ['scalar_types', 'configuration', 'native_metadata']),
                'Keep the actual admitted types and metadata unchanged in SQLite maintenance execution')
    corpus, cases = fixtures()
    return observation_values(values, corpus, cases, kind)


def native_diagnostic(value, root, field):
    job = load_worker()
    method = 'get_' + field
    job.require(root in ['item', 'child'] and method in NATIVE_METHODS and value['ok'] is False,
                'Restrict native spelling to the actual declared failed scalar E path')
    original = f'E::{root}(<root>).{method}().try_eval()'
    broken = f'E::{root}(<root>).{method}()<broken>.try_eval()'
    human, separator, expression = value['human'].rpartition(' expression=')
    job.require(value['wire']['originalExpression'] == original
        and value['wire']['expressionWithBrokenPoint'] == broken
        and separator == ' expression=' and expression == broken,
        'Keep the complete original expression and diagnostic prefix before native API spelling')
    native = f'E::{root}(<root>).{NATIVE_METHODS[method]}().tryEval()'
    native_broken = f'E::{root}(<root>).{NATIVE_METHODS[method]}()<broken>.tryEval()'
    value['wire']['originalExpression'] = native
    value['wire']['expressionWithBrokenPoint'] = native_broken
    value['human'] = human + separator + native_broken


def cpp_observations(oracle, reference, source):
    job = load_worker()
    values = job.strict_json(canonical(observations(oracle, reference, source)).encode())
    by_id = {case['id']: case for case in fixtures()[1]}
    for observed in values['cases']:
        case = by_id[observed['id']]
        if case['family'] != 'typed':
            continue
        root = 'child' if case['input']['entity'] == 'Child' else 'item'
        for operation in observed['value']['operations']:
            for projection in operation['value']['views'].values():
                if projection['expressions'] is None:
                    continue
                for field, expression in projection['expressions'].items():
                    if expression is not None and expression['ok'] is False:
                        native_diagnostic(expression, root, field)
    return values
