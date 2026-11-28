"""Compare complete Core E diagnostic records without normalization or exceptions."""
import gzip
import hashlib
import json
from pathlib import Path

from m6_expression_core_sources import ROOT, BASE, require
from run_generator_compiler import load_worker

ORIGINAL = BASE / 'm6_expression_core_original'
REPORT_SHA256 = 'aa34c0d0f2dda0dddd88b13e7ab282c631b4b9f164d4fe37ebad21f8ac29bd4f'


def canonical(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False)


def expected():
    job = load_worker()
    report_bytes = (ORIGINAL / 'report.json').read_bytes()
    require(hashlib.sha256(report_bytes).hexdigest() == REPORT_SHA256,
            'Preserve the complete measured original E diagnostic receipt')
    report = job.strict_json(report_bytes)
    require(report['complete'] is True and report['observation_count'] == 216
        and report['unchanged_tests_passed'] == 9 and all(report[name] is True for name in [
            'original_sources_unchanged', 'manifest_change_is_only_example_registration',
            'owned_tree_removed', 'reference_still_clean']),
        'Require complete original execution, source integrity and cleanup')
    fixture = ROOT / 'tests/parity/eval_location_8_2_0_original.rs'
    require(hashlib.sha256(fixture.read_bytes()).hexdigest() == report['fixture_sha256'],
            'The public original observer changed')
    data = (ORIGINAL / 'observations.json.gz').read_bytes()
    require(hashlib.sha256(data).hexdigest() == report['observations_sha256'],
            'Preserve the unmodified complete original observations')
    records = job.strict_json(gzip.decompress(data))
    ids = [f'{case}/{phase}/{profile}/{mode}' for case in range(18)
        for phase in ['original', 'marked'] for profile in ['camelCase', 'snake_case', 'PascalCase']
        for mode in ['path', 'direct']]
    require(type(records) is list and [v['id'] for v in records] == ids,
            'Require the complete ordered original matrix')
    return records


def compare(actual):
    reference = expected()
    require(type(actual) is list and canonical(actual) == canonical(reference),
            'The complete Core E paths, wire values or human rendering differ from the original')
    return len(reference)
