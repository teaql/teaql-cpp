"""Compare whole generated SQLite/E observations, including every physical statement."""
import copy
import json

from generated_query_oracle import validate_binding
from run_generator_compiler import BASE, load_worker

ORIGINAL = BASE / 'm6_generated_expression_sqlite_original_worker.json'
ORIGINAL_SHA256 = '13ae25b21b0c231e32f3684e3876c84e7a31a07a4c5db3aba02ab6ebc4e692c7'
CASES = ['school/minimal', 'school/enhanced', 'platform/list']
NATIVE_CALLS = {'get_rank()': 'getRank()', 'get_name()': 'getName()',
    'get_platform()': 'getPlatform()', 'get_advisor()': 'getAdvisor()',
    'get_school_list()': 'getSchoolList()', 'try_eval()': 'tryEval()'}


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def raw_observations(oracle, reference, source):
    job = load_worker()
    job.require(type(oracle) is dict and type(reference) is dict and type(source) is bytes,
                'Require complete compiler records and observer bytes')
    probe = validate_binding(oracle, reference, source)
    data = ORIGINAL.read_bytes()
    job.require(job.sha(data) == ORIGINAL_SHA256 and canonical(oracle) == canonical(job.strict_json(data)),
                'Preserve the complete original SQLite compiler and execution record')
    for key in ['model_sha256', 'references_before', 'configuration', 'native_metadata']:
        job.require(canonical(oracle[key]) == canonical(reference[key]), 'Preserve exact SQLite model binding')
    values = probe['observation']
    job.require(type(values) is list and [v.get('id') for v in values] == CASES
        and all(type(v['eStatements']) is int and v['eStatements'] == 0 for v in values)
        and sum(len(v['sql']) for v in values) == 5,
        'Require all three real query cases, five statements and explicit zero E database work')
    return values


def observations(oracle, reference, source):
    result = copy.deepcopy(raw_observations(oracle, reference, source))
    for row in result:
        for value in row.values():
            if type(value) is dict and value.get('ok') is False:
                for target, key in [(value, 'human'), (value['wire'], 'originalExpression'),
                                    (value['wire'], 'expressionWithBrokenPoint')]:
                    text = target[key]
                    if text is not None:
                        for rust, cpp in NATIVE_CALLS.items():
                            text = text.replace(rust, cpp)
                        target[key] = text
    return result
