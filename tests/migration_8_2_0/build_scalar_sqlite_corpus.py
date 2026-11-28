"""Build source-neutral SQLite rows and the finite builtin request inputs."""
import json
from pathlib import Path
import sqlite3
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / 'tests/parity/scalar_sqlite_corpus_8_2_0.json'
STRINGS = ['plain_text', 'large_text', 'secret_text', 'unique_text']


def fields():
    model = ET.parse(ROOT / 'tests/migration_8_2_0/models/scalar_configuration_builtin.xml').getroot()
    return [name for name in model.find('scalar_probe').attrib
            if name != 'tenant' and not name.startswith('_')]


def value(name, index):
    base = name.removeprefix('optional_')
    if index == 2 and (name.startswith('optional_') or base in ['large_text', 'json_value']):
        return None
    if base in STRINGS:
        return ['Alpha', 'beta', 'éTail'][index]
    if base in ['integer_value', 'long_value']:
        return [7, -7, 0][index]
    if base in ['float_value', 'double_value']:
        return [1.25, -1.5, 2.5][index]
    if base == 'decimal_value':
        return ['1.2300', '-7.2500', '9.25'][index]
    if base == 'bool_value':
        return [1, 0, 1][index]
    if base == 'json_value':
        return [json.dumps({'nested': ['é', None]}, ensure_ascii=False, separators=(',', ':')),
                '[1,true,null]', None][index]
    if base == 'date_value':
        return ['2024-02-29', '2024-03-01', '1970-01-01'][index]
    if base == 'time_value':
        return ['12:34:56.125', '05:06:07', '00:00:00'][index]
    if base in ['timestamp_value', 'created_at', 'updated_at']:
        return [1709254923004, 0, -1][index]
    raise ValueError('Unknown declared scalar fixture field: ' + name)


def literal(value):
    if value is None:
        return 'NULL'
    if type(value) is str:
        return "'" + value.replace("'", "''") + "'"
    if type(value) in [int, float]:
        return str(value)
    raise ValueError('SQLite fixtures require explicit scalar cells')


def build():
    names = fields()
    if len(names) != 30 or len(set(names)) != 30:
        raise ValueError('Keep every builtin model field')
    columns = ['id INTEGER', 'tenant INTEGER']
    for name in names:
        base = name.removeprefix('optional_')
        affinity = ('INTEGER' if base in ['integer_value', 'long_value', 'bool_value',
                    'timestamp_value', 'created_at', 'updated_at'] else
                    'REAL' if base in ['float_value', 'double_value'] else 'TEXT')
        columns.append(name + ' ' + affinity)
    columns.append('version INTEGER')
    sql = 'CREATE TABLE tenant_data(id INTEGER,name TEXT,version INTEGER);\n'
    sql += "INSERT INTO tenant_data VALUES(1,'Tenant',1);\n"
    sql += 'CREATE TABLE scalar_probe_data(' + ','.join(columns) + ');\n'
    rows = [[11 + index, 1, *[value(name, index) for name in names], 1] for index in range(3)]
    for row in rows:
        sql += 'INSERT INTO scalar_probe_data VALUES(' + ','.join(map(literal, row)) + ');\n'
    cases = [{'id': 'minimal', 'field': 'plain_text', 'operation': 'minimal', 'value': None}]
    cases += [{'id': name + '/projection', 'field': name, 'operation': 'projection', 'value': None}
              for name in names]
    for name in STRINGS:
        for operation, text in [('is', 'beta'), ('is_not', 'beta'), ('containing', 'ph'),
                                ('starting_with', 'A'), ('ending_with', 'Tail')]:
            cases.append({'id': name + '/' + operation, 'field': name,
                          'operation': operation, 'value': text})
        for operation in ['is_null', 'is_not_null']:
            cases.append({'id': 'optional_' + name + '/' + operation, 'field': 'optional_' + name,
                          'operation': operation, 'value': None})
    for name in ['plain_text', 'unique_text']:
        for operation, text in [('not_containing', 'ph'), ('not_starting_with', 'A'),
                                ('not_ending_with', 'Tail'), ('sounding_like', 'Alpha')]:
            cases.append({'id': name + '/' + operation, 'field': name,
                          'operation': operation, 'value': text})
    if len(cases) != 67 or len({case['id'] for case in cases}) != 67:
        raise ValueError('Keep the finite complete scalar request set')
    return {'schema': 'teaql.cpp.scalar_sqlite_cases.v1', 'sql': sql,
            'columns': ['id', 'tenant', *names, 'version'], 'rows': rows, 'cases': cases}


def validate_fixture(data):
    if json.dumps(data, sort_keys=True, allow_nan=False) != json.dumps(build(), sort_keys=True, allow_nan=False):
        raise ValueError('Keep the declared source-neutral input derivation')
    connection = sqlite3.connect(':memory:')
    try:
        connection.executescript(data['sql'])
        rows = [list(row) for row in connection.execute('SELECT * FROM scalar_probe_data ORDER BY id')]
        if rows != data['rows'] or [row[1] for row in connection.execute('PRAGMA table_info(scalar_probe_data)')] != data['columns']:
            raise ValueError('Preserve every physical field and input cell')
    finally:
        connection.close()


def main():
    if OUTPUT.exists():
        raise ValueError('Preserve the previous SQLite scalar inputs')
    data = build()
    validate_fixture(data)
    OUTPUT.write_text(json.dumps(data, ensure_ascii=False, indent=2) + '\n')
    print('Created 67 source-neutral SQLite requests over 33 physical columns')


if __name__ == '__main__':
    main()
