"""Complete generated E profile/relationship records with native spellings only."""
import copy
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import BASE, load_worker

REFERENCES = {
    'CamelCase': ('m6_generated_expression_camel_original_worker.json', 'afcddabbde2515dda324a9cafb51a8a6bb86d0fee5a21e89c926c704a729ff6b'),
    'SnakeCase': ('m6_generated_expression_snake_original_worker.json', '0004c1071f785f88dc89fb74b270e72909319d7e23e62f747b403e74299f8ee9'),
    'PascalCase': ('m6_generated_expression_pascal_original_worker.json', 'c3d3182badb5d6414f175d669d512904b3df11d56eb2c75fc2e392c4023d4c71'),
}
CASES = ['field/missing', 'field/null', 'field/value', 'forward/missing/name',
         'forward/null', 'list/missing/first/field']
NATIVE_CALLS = {'get_optional_rank()': 'getOptionalRank()', 'get_platform()': 'getPlatform()',
    'get_name()': 'getName()', 'get_advisor()': 'getAdvisor()',
    'get_school_list()': 'getSchoolList()', 'try_eval()': 'tryEval()'}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def raw_observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete compiler documents and observer bytes')
    probe = validate_binding(oracle, reference, source)
    values = probe['observation']
    job.require(type(values) is dict and set(values) == {'profile', 'cases'}
        and type(values['profile']) is str and values['profile'] in REFERENCES
        and type(values['cases']) is list and [v.get('id') for v in values['cases']] == CASES,
        'Require every complete generated profile case')
    name, checksum = REFERENCES[values['profile']]
    data = (BASE / name).read_bytes()
    job.require(job.sha(data) == checksum and canonical(oracle) == canonical(job.strict_json(data)),
                'Preserve the complete measured original profile compiler result')
    for key in ['model_sha256', 'references_before', 'configuration', 'native_metadata']:
        job.require(canonical(oracle[key]) == canonical(reference[key]), 'Preserve exact profile/reference binding')
    return values


def observations(oracle, reference, source):
    values = raw_observations(oracle, reference, source)
    result = copy.deepcopy(values)
    for row in result['cases']:
        if row['ok'] is False:
            for target, key in [(row, 'human'), (row['wire'], 'originalExpression'),
                                (row['wire'], 'expressionWithBrokenPoint')]:
                text = target[key]
                if text is not None:
                    for rust, cpp in NATIVE_CALLS.items():
                        text = text.replace(rust, cpp)
                    target[key] = text
    return result
