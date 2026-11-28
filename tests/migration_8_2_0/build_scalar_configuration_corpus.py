"""Create the finite builtin scalar fixture; expected results come from Rust."""
import json
from pathlib import Path
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / 'tests/parity/scalar_configuration_corpus_8_2_0.json'
VALUES = {
    'plain_text': 'é🐾', 'large_text': 'é🐾', 'secret_text': 'fixture', 'unique_text': 'é🐾',
    'integer_value': 7, 'long_value': '9223372036854775807',
    'float_value': 1.25, 'double_value': 2.5, 'decimal_value': '123.4500',
    'bool_value': True, 'json_value': {'nested': [1, None, 'é']},
    'date_value': '2024-02-29', 'time_value': '12:34:56.125',
    'timestamp_value': '2024-03-01T01:02:03.004Z',
    'created_at': '2024-03-01T01:02:03.004Z', 'updated_at': '2024-03-01T01:02:03.004Z',
}


def camel(value):
    head, *tail = value.split('_')
    return head + ''.join(part[:1].upper() + part[1:] for part in tail)


def build():
    model = ET.parse(ROOT / 'tests/migration_8_2_0/models/scalar_configuration_builtin.xml').getroot()
    probe = model.find('scalar_probe')
    fields = [name for name in probe.attrib if name != 'tenant' and not name.startswith('_')]
    if set(fields) != set(VALUES) | {'optional_' + name for name in VALUES if name not in {'created_at', 'updated_at'}}:
        raise ValueError('The scalar corpus must cover the complete declared field set')
    cases = []
    for field in fields:
        base = field.removeprefix('optional_')
        for state in ('missing', 'null', 'value', 'wrong_type'):
            payload = {'id': '7', 'version': '1'}
            if state != 'missing':
                payload[camel(field)] = (None if state == 'null' else VALUES[base]
                    if state == 'value' else ['wrong', 'shape'])
            cases.append({'id': field + '/' + state, 'profile': 'camel', 'field': field,
                          'payload': json.dumps(payload, ensure_ascii=False, separators=(',', ':'))})
    for field in ('plain_text', 'large_text', 'secret_text', 'unique_text'):
        for profile in ('snake', 'pascal'):
            name = field if profile == 'snake' else camel(field)[:1].upper() + camel(field)[1:]
            cases.append({'id': field + '/profile/' + profile, 'profile': profile, 'field': field,
                          'payload': json.dumps({'id' if profile == 'snake' else 'Id': '7', name: 'é🐾'},
                                               ensure_ascii=False, separators=(',', ':'))})
    for field in ('plain_text', 'large_text', 'secret_text', 'unique_text'):
        for label, value in [('empty', ''), ('unicode_at_bound', 'é' * 8), ('unicode_over_bound', 'é' * 9)]:
            cases.append({'id': field + '/length/' + label, 'profile': 'camel', 'field': field,
                          'payload': json.dumps({'id': '7', camel(field): value}, ensure_ascii=False,
                                               separators=(',', ':'))})
    if len({row['id'] for row in cases}) != len(cases):
        raise ValueError('Scalar input identities must be unique')
    return {'schema': 'teaql.cpp.scalar_configuration_cases.v1', 'cases': cases}


def main():
    if OUTPUT.exists():
        raise ValueError('Preserve the previous scalar corpus')
    OUTPUT.write_text(json.dumps(build(), indent=2, ensure_ascii=False) + '\n')
    print(f'Created {len(build()["cases"])} source-neutral scalar inputs')


if __name__ == '__main__':
    main()
