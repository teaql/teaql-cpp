"""Admit fresh, unchanged constant-topology execution and extension records."""
import collections
import copy
import gzip
import itertools
import json
import re
import xml.etree.ElementTree as ET

from generated_query_oracle import validate_binding
from generated_sample_types_oracle import compiler_inputs
from materialize_constant_topology_probe import TEMPLATE, variants
from run_generator_compiler import ROOT, BASE, load_worker

CORPUS = ROOT / 'tests/parity/constant_topology_corpus_8_2_0.json'
OPTIONAL_CORPUS = ROOT / 'tests/parity/constant_topology_optional_corpus_8_2_0.json'
CORPUS_SHA256 = 'b6224c82ee36a4917335bc7101cd330715f42e906947490d14499d4b93d0c272'
OPTIONAL_SHA256 = '161f77496e144c0cfdeb05678b0e95b29c6e10464eb359e996ee74b83efae0cc'
TEMPLATE_SHA256 = 'b67ca8efacf38944b58dcf1abe78f584f017851da9014e4b9e6951c33adb3c00'
MATERIALIZER_SHA256 = 'b37ad97fbd7d17f1dfe287d2867c6f3939df818ab869d39233cb6d1abff0a237'
KINDS = ['ordered', 'reversed', 'missing_target_one', 'foreign_value_one',
         'self_reference_required', 'optional_forward', 'self_reference',
         'cycle_pair', 'cycle_three', 'depth_exceeded']
NATIVE_CALLS = {'get_category()': 'getCategory()', 'get_parent()': 'getParent()',
                'get_code()': 'getCode()', 'try_eval()': 'tryEval()'}
NATIVE_METHODS = {'select_category_with': 'selectCategoryWith', 'select_parent': 'selectParent'}
ORIGINALS = {
    'self_reference': '7402d1e104c77f8b36ff8cbd7d3296e46e61c364ef7eb20966d4584a7f72a0f9',
    'optional_forward': '77aa17c19063d8d77891c8408ee7b548aea687bf4c291d51a6ddaef53911475c',
    'foreign_value_one': '0976d903f9dcec430a8034f3995949835d03592d5a657ac7e297e08aea282202',
    'reversed': '928ea5d2b5c8dce3a5e905ab781fcb51a301d0a457367cdd72c47f24a10df3ba',
    'self_reference_required': '60e8230a19509413615aac2b1cf40b02a27507fb2ff5816570e78b7acedb8286',
    'missing_target_one': 'e38ae1be2749451e9e6932df6fa32fc27949c48e63116079c054045c312415f1',
    'ordered': '381709a82c5b41f01332b1857fab2b765d3cfc12c2533b862ea8a7b98fe2fb65',
}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def fixtures(kind):
    job = load_worker()
    raw = CORPUS.read_bytes()
    job.require(job.sha(raw) == CORPUS_SHA256, 'Keep all ten current topology declarations and historical inputs')
    data = job.strict_json(raw)
    job.require(data['schema'] == 'teaql.cpp.constant_topology_cases.v1'
        and data['historical_expected_results_used'] is False
        and [model['kind'] for model in data['models']] == KINDS,
        'Use authentic current inputs without historical expected results')
    expected = []
    counts = collections.Counter()
    job.require([(group['kind'], group['family'], group['count']) for group in data['groups']] ==
        [(name, 'execution', 96) for name in KINDS[:5]] +
        [(name, 'extensions', 960) for name in ['ordered', 'reversed', 'self_reference_required']],
        'Keep every distinct historical topology and extension family in source order')
    for group in data['groups']:
        previous = ROOT / group['historical_input_artifact']
        job.require(job.sha(previous.read_bytes()) == group['historical_input_sha256'],
                    'Preserve exact historical stimulus provenance')
        rows = job.strict_json(gzip.decompress(previous.read_bytes()))['cases']
        job.require(len(rows) == group['count'] == (96 if group['family'] == 'execution' else 960),
                    'Keep every bootstrap and extension combination')
        for index, row in enumerate(rows):
            expected.append(dict(id=f"{group['kind']}/{group['family']}/{index:03d}",
                kind=group['kind'], family=group['family'], input=row['input']))
        counts[group['family']] += len(rows)
    job.require(counts == {'execution': 480, 'extensions': 2880}
        and canonical(data['cases']) == canonical(expected), 'Retain all 3,360 exact historical stimuli')
    for model in data['models']:
        paths = [ROOT / model[key] for key in ['source_model', 'model']]
        job.require(all(job.sha(path.read_bytes()) == model[key] for path, key in
            zip(paths, ['source_model_sha256', 'model_sha256'])), 'Preserve both topology model identities')
        before, after = [ET.fromstring(path.read_bytes()) for path in paths]
        job.require(after.attrib['name'] == 'cpp_constant_topology_' + model['kind'] + '_8_2_0'
            and after.attrib['teaql_rs_version'] == '8.2.0'
            and after.attrib['teaql_rs_generated_symbols'] == 'true', 'Use the locked current model configuration')
        for key in ['name', 'teaql_rs_version', 'teaql_rs_generated_symbols']:
            before.attrib.pop(key, None)
            after.attrib.pop(key, None)
        def shape(element):
            return [element.tag, element.attrib, [shape(child) for child in element]]
        job.require(shape(before) == shape(after), 'Preserve dependency order, references and all constant seeds')
    if kind in ['optional_forward', 'self_reference']:
        raw = OPTIONAL_CORPUS.read_bytes()
        job.require(job.sha(raw) == OPTIONAL_SHA256, 'Keep complete new optional-reference inputs')
        optional = job.strict_json(raw)
        job.require(optional['base_corpus'] == str(CORPUS.relative_to(ROOT))
            and optional['base_corpus_sha256'] == CORPUS_SHA256
            and optional['historical_expected_results_used'] is False
            and optional['new_optional_inputs'] is True, 'Bind new optional inputs to the complete declaration matrix')
        expected = []
        for optional_kind in ['optional_forward', 'self_reference']:
            combinations = itertools.product(['fresh', 'existing', 'drift', 'missing', 'deleted', 'extra'],
                ['plain', 'checker', 'behavior', 'combined'], [1, 2], [False, True])
            for index, (state, module, rounds, logging) in enumerate(combinations):
                expected.append(dict(id=f'{optional_kind}/execution/{index:03d}', kind=optional_kind,
                    family='execution', input=dict(state=state, module=module, rounds=rounds, logging=logging)))
        job.require(canonical(optional['cases']) == canonical(expected) and len(expected) == 192,
                    'Retain all optional-reference execution stimuli')
    selected = [case for case in expected if case['kind'] == kind]
    job.require(len(selected) == (1056 if kind in ['ordered', 'reversed', 'self_reference_required'] else 96),
                'A runtime observation must have its entire declared input set')
    return raw, selected


def snapshot(value):
    job = load_worker()
    job.require(type(value) is dict and set(value) == {'platform', 'category', 'status', 'ids'},
                'Keep every physical entity table and ID-space table')
    job.require(all(entry is None or (type(entry) is list and all(type(row) is dict for row in entry))
                    for entry in value.values()), 'Preserve absent tables separately from empty tables and physical NULL')


def observation_values(values, raw, cases, kind):
    job = load_worker()
    job.require(type(values) is dict and set(values) == {'input', 'kind', 'cases'}
        and values['input'] == raw.decode() and values['kind'] == kind
        and type(values['cases']) is list and len(values['cases']) == len(cases),
        'Keep the exact complete topology inputs and current outcomes')
    for observed, case in zip(values['cases'], cases):
        value = observed['value']
        job.require(set(observed) == {'id', 'value'} and observed['id'] == case['id']
            and set(value) == {'warmup_error', 'rounds', 'hooks'}
            and (value['warmup_error'] is None or type(value['warmup_error']) is str)
            and type(value['hooks']) is list and len(value['rounds']) == case['input']['rounds'],
            'Preserve every warmup, Context round and ordered extension callback')
        for round_value in value['rounds']:
            job.require(set(round_value) == {'before', 'after', 'after_close', 'error', 'root',
                'values', 'query_error', 'logs'}, 'Keep complete schema, Q/E and post-close physical observations')
            for name in ['before', 'after', 'after_close']:
                snapshot(round_value[name])
            for name in ['error', 'query_error']:
                job.require(round_value[name] is None or type(round_value[name]) is str,
                            'Retain full original errors without classification or normalization')
            job.require(type(round_value['values']) is list and type(round_value['logs']) is list,
                        'Retain ordered typed rows and actual SQL entries')
            for row in round_value['values']:
                job.require(set(row) == {'id', 'version', 'code', 'category_id', 'category', 'parent', 'expression'},
                            'Keep identifier, reference and all typed E reads')
                for name in ['category', 'parent', 'expression']:
                    expression = row[name]
                    job.require(set(expression) == {'state', 'value', 'wire'}
                        and expression['state'] in ['Value', 'Null', 'NotLoaded', 'NotApplicable'],
                        'Keep structured NotLoaded, actual NULL and present values distinct')
            for entry in round_value['logs']:
                job.require(set(entry) == {'sql', 'params', 'comment', 'purpose', 'audit_as'}
                    and type(entry['sql']) is str and type(entry['params']) is list,
                    'Keep complete SQL, ordered bindings and intent')
    return values


def raw_observations(oracle, reference, source):
    job = load_worker()
    values = validate_binding(oracle, reference, source)['observation']
    kind = values['kind']
    job.require(kind in ORIGINALS, 'Require an actually qualified current original model')
    original = (BASE / f'm6_constant_topology_{kind}_original_worker.json').read_bytes()
    job.require(job.sha(original) == ORIGINALS[kind]
        and canonical(oracle) == canonical(job.strict_json(original)), 'Keep the full current original behavior exact')
    job.require(job.sha(TEMPLATE.read_bytes()) == TEMPLATE_SHA256
        and job.sha((ROOT / 'tests/migration_8_2_0/materialize_constant_topology_probe.py').read_bytes()) == MATERIALIZER_SHA256,
        'Bind the complete maintained source template and materialization rules')
    variant = 'constant_topology_self_8_2_0_original.rs' if kind in ['self_reference', 'self_reference_required'] else 'constant_topology_8_2_0_original.rs'
    job.require(source == variants()[ROOT / 'tests/parity' / variant].encode(),
                'Compile the exact declared original observer variant')
    compiler_inputs(oracle)
    raw, cases = fixtures(kind)
    return observation_values(values, raw, cases, kind)


def native_observations(values):
    """Adapt only declared API call spellings in diagnostic/operation method slots."""
    job = load_worker()
    result = copy.deepcopy(values)
    for case in result['cases']:
        for round_value in case['value']['rounds']:
            for row in round_value['values']:
                for name in ['category', 'parent', 'expression']:
                    value = row[name]
                    if value['state'] != 'NotLoaded':
                        continue
                    for key in ['originalExpression', 'expressionWithBrokenPoint']:
                        text = value['wire'][key]
                        calls = re.findall(r'\.([A-Za-z_]+\(\))', text)
                        job.require(calls and all(call in NATIVE_CALLS for call in calls)
                            and calls[-1] == 'try_eval()', 'Require authentic original E calls in declared diagnostic slots')
                        for rust, cpp in NATIVE_CALLS.items():
                            text = text.replace('.' + rust, '.' + cpp)
                        value['wire'][key] = text
        for hook in case['value']['hooks']:
            if hook['kind'] != 'select':
                continue
            query = hook['query']
            job.require(not any('method: Some("' + name + '")' in query for name in NATIVE_METHODS.values()),
                        'Retain original relation operation spellings before explicit native adaptation')
            for rust, cpp in NATIVE_METHODS.items():
                query = query.replace('method: Some("' + rust + '")', 'method: Some("' + cpp + '")')
            hook['query'] = query
    return result


def observations(oracle, reference, source):
    return native_observations(raw_observations(oracle, reference, source))
