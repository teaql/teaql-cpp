"""Admit complete public generated readonly subtype observations without normalization."""
from generated_query_oracle import validate_binding
from run_generator_compiler import load_worker

HINTS = ['missing', 'null', 'School', 'Academy', 'ResearchAcademy', 'Platform',
         'Unknown', 'school', '', 'integer', 'unsigned', 'boolean', 'typed_null',
         'json_string', 'json_null', 'invalid_hint_bad_scalar']
MODELS = {'school': ('School', 'Academy'), 'academy': ('Academy', 'ResearchAcademy'),
          'research_academy': ('ResearchAcademy',), 'platform': ('Platform',)}
CASES = [prefix + '/' + hint for prefix in MODELS for hint in HINTS]


def observations(oracle, reference, source):
    job = load_worker()
    probe = validate_binding(oracle, reference, source)
    job.require(probe == reference.get('maintainer_probe'),
                'Readonly view observations must be the complete sealed reference probe')
    values = probe['observation']
    job.require(type(values) is list and len(values) == len(CASES)
                and all(type(row) is dict for row in values)
                and [row.get('id') for row in values] == CASES,
                'Require every generated readonly view case in its original order')
    for row in values:
        prefix, hint = row['id'].split('/', 1)
        names = MODELS[prefix]
        success = hint in ['missing', 'null', *names]
        job.require(type(row.get('ok')) is bool and row['ok'] == success,
                    'Preserve native/direct subtype admission and every explicit refusal')
        if not success:
            job.require(set(row) == {'id', 'ok', 'entity', 'message'}
                        and row['entity'] == names[0]
                        and row['message'] == 'invalid or ambiguous subtype metadata for typed view',
                        'Preserve the exact original subtype error and validation precedence')
        else:
            identity = names[0] if hint in ['missing', 'null'] else hint
            presentation = None if hint in ['missing', 'null'] else hint
            job.require(set(row) == {'id', 'ok', 'static_type', 'runtime_type',
                        'clone_runtime_type', 'shared_graph_runtime_type', 'type_property',
                        'type_present', 'mutation_has_type', 'json_type'}
                        and row['static_type'] == names[0]
                        and all(row[key] == identity for key in ['runtime_type',
                            'clone_runtime_type', 'shared_graph_runtime_type'])
                        and all(row[key] is False for key in ['type_property',
                            'type_present', 'mutation_has_type'])
                        and row['json_type'] == presentation,
                        'Preserve readonly identity, graph attachment and presentation/mutation boundaries')
    return values
