"""Partition the proposed request set using actual original method diagnostics."""
import hashlib
import json
from pathlib import Path
import re

from build_scalar_sqlite_corpus import ROOT, OUTPUT, validate_fixture

DESTINATION = ROOT / 'tests/parity/scalar_sqlite_admitted_corpus_8_2_0.json'
RECEIPT = ROOT / 'measurements/migration/2026_11_23_rust_8_2_0/m6_scalar_sqlite_admission.json'


def derive(raw, failure):
    validate_fixture(raw)
    if failure.get('complete') is not False:
        raise ValueError('Keep the actual failed original observer compilation')
    steps = [row for row in failure['steps'] if row['label'] == 'maintainer_probe_compile']
    if len(steps) != 1 or steps[0]['exit_code'] == 0:
        raise ValueError('Require the original terminal method diagnostics')
    methods = re.findall(r'error\[E0599\]: no method named `([^`]+)`', steps[0]['stderr'])
    unavailable = ['with_' + name + '_' + operation for name in ['large_text', 'secret_text']
                   for operation in ['containing', 'starting_with', 'ending_with']]
    null_aliases = ['with_optional_' + name + '_' + operation
                    for name in ['plain_text', 'large_text', 'secret_text', 'unique_text']
                    for operation in ['is_null', 'is_not_null']]
    if len(methods) != 14 or set(methods) != set(unavailable + null_aliases):
        raise ValueError('Keep the six unavailable operations and eight corrected Rust NULL spellings')
    result = dict(raw)
    result['cases'] = [row for row in raw['cases'] if 'with_' + row['field'] + '_' + row['operation'] not in unavailable]
    if len(result['cases']) != 61:
        raise ValueError('Execute every originally admitted case')
    return result, unavailable, null_aliases


def main():
    failure_path = ROOT / 'measurements/migration/2026_11_23_rust_8_2_0/m6_scalar_sqlite_original_worker.json'
    raw_bytes, failed_bytes = OUTPUT.read_bytes(), failure_path.read_bytes()
    result, unavailable, aliases = derive(json.loads(raw_bytes), json.loads(failed_bytes))
    if DESTINATION.exists() or RECEIPT.exists():
        raise ValueError('Preserve the preceding request admission evidence')
    DESTINATION.write_text(json.dumps(result, ensure_ascii=False, indent=2) + '\n')
    RECEIPT.write_text(json.dumps(dict(schema='teaql.cpp.scalar_sqlite_admission.v1',
        raw_input_sha256=hashlib.sha256(raw_bytes).hexdigest(),
        failed_worker_sha256=hashlib.sha256(failed_bytes).hexdigest(),
        admitted_input_sha256=hashlib.sha256(DESTINATION.read_bytes()).hexdigest(),
        unavailable_methods=unavailable, rust_null_spelling_corrections=aliases,
        raw_inputs=67, admitted_inputs=61, source_boundary_inputs=6,
        expected_results_invented=False, whole_goal_complete=False), indent=2) + '\n')
    print('Retained 67 proposed inputs: execute 61 and qualify six original API refusals')


if __name__ == '__main__':
    main()
