"""Exact shared operation sequences; observer code never chooses the inputs."""
import copy
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CORPUS = ROOT / 'tests/parity/indexed_mutation_values_corpus_8_2_0.json'
REFERENCE = ROOT / '.reference/teaql_rs_8_2_0'
COMMIT = 'ebbc6c3ef3f241e4f35f4db997944fe31853cc51'


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def strict_json(text):
    def pairs(items):
        result = {}
        for key, value in items:
            require(key not in result, 'Duplicate JSON key')
            result[key] = value
        return result
    return json.loads(text, object_pairs_hook=pairs,
                      parse_constant=lambda _: (_ for _ in ()).throw(ValueError('Nonfinite JSON')))


def canonical_cases():
    integer = {'kind': 'i64', 'value': '7'}
    variants = [integer, {'kind': 'u64', 'value': '18446744073709551615'},
        {'kind': 'text', 'value': 'quoted " text\n资料'}, {'kind': 'typed_null'},
        {'kind': 'null'}, {'kind': 'bool', 'value': False}, {'kind': 'nan'},
        {'kind': 'list', 'value': [integer, {'kind': 'typed_null'}]},
        {'kind': 'object', 'value': {'nested': {'kind': 'list', 'value': [integer]}}}]
    cases = []
    def append(label, layout, actions, entries=None, capacity=0):
        cases.append({'case': label, 'layout': layout, 'capacity': capacity,
                      'entries': entries or [], 'actions': actions})
    for layout in [None, 0, 1]:
        for index, value in enumerate(variants):
            append(f'values_{layout}_{index}', layout, [
                {'op': 'insert', 'name': 'name', 'value': value},
                {'op': 'insert', 'name': 'aaa', 'value': value},
                {'op': 'insert', 'name': 'zzz', 'value': integer},
                {'op': 'get', 'name': 'name'}, {'op': 'contains', 'name': 'missing'},
                {'op': 'legacy_read'}, {'op': 'clone', 'extra': 18446744073709551615},
                {'op': 'copy_map'}, {'op': 'row'},
                {'op': 'insert', 'name': 'name', 'value': integer},
                {'op': 'legacy_read'}, {'op': 'remove', 'name': 'missing'},
                {'op': 'legacy_read'}, {'op': 'remove', 'name': 'aaa'},
                {'op': 'legacy_write', 'name': 'name', 'value': value},
                {'op': 'bind', 'layout': 0}, {'op': 'into_fields'}], capacity=99)
    for layout in [None, 0, 1]:
        for supplied in [0, 1]:
            for slot in [0, 1, 2, 3, 4294967295]:
                append(f'admission_{layout}_{supplied}_{slot}', layout, [
                    {'op': 'get_slot', 'layout': supplied, 'slot': slot},
                    {'op': 'slot', 'layout': supplied, 'slot': slot, 'value': integer},
                    {'op': 'field', 'layout': supplied, 'slot': slot, 'value': {'kind': 'typed_null'}},
                    {'op': 'get_slot', 'layout': supplied, 'slot': slot},
                    {'op': 'bind', 'layout': supplied},
                    {'op': 'field_name', 'layout': supplied, 'slot': slot},
                    {'op': 'legacy_read'}, {'op': 'bind', 'layout': supplied},
                    {'op': 'remove', 'name': 'id'}, {'op': 'into_map'}])
    for layout in [None, 0, 1]:
        for other_layout in [None, 0, 1]:
            for populated in [False, True]:
                append(f'merge_{layout}_{other_layout}_{populated}', layout, [
                    {'op': 'legacy_read'}, {'op': 'merge', 'other': {'layout': other_layout,
                        'capacity': 1, 'entries': [['name', integer], ['aaa', variants[2]]]}},
                    {'op': 'clone', 'extra': 0}, {'op': 'row'}, {'op': 'into_fields'}],
                    entries=[['payload', variants[7]]] if populated else [])
    for layout in [None, 0, 1]:
        append(f'empty_{layout}', layout, [
            {'op': 'clone', 'extra': 0}, {'op': 'copy_map'}, {'op': 'row'},
            {'op': 'into_fields'}, {'op': 'into_map'}])
        append(f'named_identity_{layout}', layout, [
            {'op': 'field', 'layout': None, 'name': 'name', 'value': integer},
            {'op': 'field', 'layout': None, 'name': '_extra', 'value': variants[2]},
            {'op': 'legacy_read'}, {'op': 'into_fields'}])
    return cases


def validate_corpus(value):
    require(type(value) is dict and set(value) == {'schema', 'runtime_commit', 'cases'}, 'Wrong corpus envelope')
    require(value['schema'] == 'teaql.cpp.indexed_mutation_values_corpus.v1' and value['runtime_commit'] == COMMIT,
            'Wrong locked reference')
    require(json.dumps(value['cases'], sort_keys=True) == json.dumps(canonical_cases(), sort_keys=True),
            'Complete canonical operation sequences are required')
    return value['cases']


def validate_results(records, cases):
    require(type(records) is list and len(records) == len(cases), 'All cases must execute')
    for record, case in zip(records, cases):
        require(type(record) is dict and set(record) == {'case', 'steps'} and record['case'] == case['case'], 'Case order or shape differs')
        require(type(record['steps']) is list and len(record['steps']) == len(case['actions']), 'All operation states are required')
        for step in record['steps']:
            require(type(step) is dict and set(step) == {'outcome', 'len', 'empty', 'layout', 'debug', 'pretty', 'entries', 'fields'}, 'Incomplete state record')
            require(type(step['len']) is int and step['len'] >= 0 and type(step['empty']) is bool
                    and step['empty'] == (step['len'] == 0), 'Invalid length observation')
            require(step['layout'] is None or type(step['layout']) is int and step['layout'] in [0, 1], 'Invalid layout identity')
            require(all(type(step[name]) is str and step[name] for name in ['debug', 'pretty']), 'Complete raw diagnostics required')
            for name in ['entries', 'fields']:
                require(type(step[name]) is list and len(step[name]) == step['len'] and
                        all(type(pair) is list and len(pair) == 2 and all(type(item) is str for item in pair) for pair in step[name]), 'Complete ordered entries and identities required')
            require(type(step['outcome']) is dict and set(step['outcome']) in [{'value'}, {'error'}], 'Exactly one outcome required')
            if 'error' in step['outcome']:
                require(type(step['outcome']['error']) is str and step['outcome']['error'], 'Complete rejection message required')
    return records


if __name__ == '__main__':
    require(not CORPUS.exists(), 'Shared corpus is immutable once created')
    CORPUS.write_text(json.dumps({'schema': 'teaql.cpp.indexed_mutation_values_corpus.v1',
        'runtime_commit': COMMIT, 'cases': canonical_cases()}, indent=2, ensure_ascii=False) + '\n')
