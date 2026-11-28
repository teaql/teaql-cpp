"""Keep complete original generated SQLite view outcomes and physical statements."""
from generated_query_oracle import validate_binding
from run_generator_compiler import load_worker

CASES = ['root_full', 'root_minimal', 'root_id_only', 'root_children',
         'root_type_group', 'child_full', 'child_children', 'deep_full']
STATEMENTS = [1, 1, 1, 3, 0, 1, 2, 1]
ERRORS = {
    'root_children': 'Graph("School: invalid or ambiguous subtype metadata for typed view")',
    'root_type_group': 'Graph("SQL compile error: unknown field: type_group")',
}


def observations(oracle, reference, source):
    job = load_worker()
    probe = validate_binding(oracle, reference, source)
    job.require(probe == reference.get('maintainer_probe'),
                'Keep the exact sealed original SQLite view probe and its complete output')
    values = probe['observation']
    job.require(type(values) is list and len(values) == len(CASES)
                and all(type(row) is dict and set(row) == {'id', 'rows', 'error', 'sql'} for row in values)
                and [row['id'] for row in values] == CASES,
                'Every actual SQLite view case, including reference refusals, is required')
    for row, statements in zip(values, STATEMENTS):
        job.require(type(row['sql']) is list and len(row['sql']) == statements
                    and all(type(sql) is str and bool(sql) for sql in row['sql'])
                    and row['error'] == ERRORS.get(row['id']),
                    'Retain every physical statement and the precise original execution outcome')
        if row['id'] in ERRORS:
            job.require(row['rows'] is None, 'A refused original query supplies no successful rows')
            continue
        expected_ids = ([22] if row['id'] == 'deep_full' else
                        [21, 22] if row['id'].startswith('child_') else [11, 21, 22])
        job.require(type(row['rows']) is list and len(row['rows']) == len(expected_ids)
                    and all(type(entity) is dict and set(entity) == {'id', 'static_type',
                        'runtime_type', 'type_property', 'mutation_has_type', 'name_present',
                        'name', 'json_type', 'type_group'} for entity in row['rows'])
                    and [entity['id'] for entity in row['rows']] == expected_ids,
                    'Retain every complete generated typed row and its original population')
        for entity in row['rows']:
            static = ('ResearchAcademy' if row['id'] == 'deep_full' else
                      'Academy' if row['id'].startswith('child_') else 'School')
            runtime = (static if entity['id'] == 11 or row['id'] == 'deep_full' else
                       'ResearchAcademy' if static == 'Academy' and entity['id'] == 22 else 'Academy')
            name_present = row['id'] != 'root_id_only'
            name = {11: 'base', 21: 'academy', 22: 'research'}[entity['id']] if name_present else None
            job.require(type(entity['id']) is int and entity['static_type'] == static
                        and entity['runtime_type'] == runtime
                        and entity['type_property'] is False and entity['mutation_has_type'] is False
                        and entity['name_present'] is name_present and entity['name'] == name
                        and entity['json_type'] == (None if row['id'] == 'deep_full' else runtime)
                        and entity['type_group'] is None,
                        'Preserve next-subtype identity, omitted fields and readonly carrier boundaries')
    return values
