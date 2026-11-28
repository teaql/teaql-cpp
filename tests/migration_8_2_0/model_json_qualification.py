"""Replay the complete retained original JSON corpus against the current runtime."""
import argparse
import copy
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import compare_model_json as gate

ROOT = Path(__file__).resolve().parents[2]
BASE = ROOT / 'measurements/migration/2026_11_23_rust_8_2_0'
REFERENCE = ROOT / '.reference/teaql_rs_8_2_0'
REPORT = BASE / 'model_json_differential.json'
OUTCOMES = BASE / 'model_json_differential_outcomes.json'
CORPUS = Path(__file__).with_name('model_json_corpus.json')
REPORT_SHA256 = 'a3f175d3d7f8bcb284878835f4c25d8fbfcb6d6695c184c921ddd7c783e91a49'
OUTCOMES_SHA256 = '323ef5760f98a847d734a46d7be4a9645f37516bd610a88129ec5210de5677e5'


def require(condition, message):
    if not condition:
        raise gate.ContractError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def validate_report(report):
    require(hashlib.sha256((json.dumps(report, indent=2) + '\n').encode()).hexdigest()
            == REPORT_SHA256, 'Original model JSON receipt differs')


def validate_outcomes(rows, cases):
    require(type(rows) is list and len(rows) == len(cases) == 732,
            'The complete original model JSON corpus is required')
    for row, case in zip(rows, cases):
        require(type(row) is dict and set(row) == {'name', 'equal', 'original', 'candidate'},
                'Invalid original model JSON outcome')
        require(row['name'] == case['name'] and row['equal'] is True,
                'Original model JSON cases changed or did not match')
        gate.validate_output(row['original'])
        gate.validate_output(row['candidate'])
        require(gate.equivalent(row['original'], row['candidate']),
                'A retained successful model JSON comparison differs')
    return [row['original'] for row in rows]


def original(report_path=REPORT):
    require(digest(report_path) == REPORT_SHA256, 'Original model JSON receipt bytes changed')
    report = gate.checked_json(Path(report_path).read_text())
    validate_report(report)
    require(report['commit'] == 'ebbc6c3ef3f241e4f35f4db997944fe31853cc51'
            and report['build_exit_code'] == report['compare_exit_code'] == 0
            and report['comparisons'] == report['matching_comparisons'] == 732
            and all(report[key] is True for key in ['dependency_versions_equal_reference',
                    'disposable_outputs_removed', 'source_worktree_clean',
                    'reference_source_hashes_unchanged']), 'Original model JSON execution incomplete')
    for path, key in [(CORPUS, 'corpus_sha256'), (Path(gate.__file__), 'comparison_sha256'),
                      (Path(__file__).with_name('original_model_json.rs'), 'fixture_sha256'),
                      (REFERENCE / 'Cargo.lock', 'reference_lock_sha256'),
                      (OUTCOMES, 'outcomes_sha256')]:
        require(digest(path) == report[key], 'Original model JSON observer changed: ' + str(path))
    require(digest(OUTCOMES) == OUTCOMES_SHA256, 'Original model JSON observations changed')
    # The original receipt preserves its collector revision. This gate replays
    # its retained outputs without running the subsequently hardened collector.
    # Bind that current collector separately; do not relabel the old execution.
    require(digest(Path(__file__).with_name('run_model_json_oracle.py')) ==
            'c0b7158ae73aa7c94f648bc0b8a0b00417eb006f3a1b41d4d795b9d7c3a1db25',
            'The separately qualified current JSON collector changed')
    require(all(digest(REFERENCE / name) == sha for name, sha in
                report['reference_source_hashes'].items()), 'Original model JSON source changed')
    cases = gate.validate_cases(gate.checked_json(CORPUS.read_text()))
    return cases, validate_outcomes(gate.checked_json(OUTCOMES.read_text()), cases)


def compare(cases, expected, actual):
    outcomes = gate.compare(cases, expected, actual)
    require(all(row['equal'] is True for row in outcomes), 'Current model JSON differs from original')


def controls(cases, expected):
    count = 0

    def reject(callback):
        nonlocal count
        try:
            callback()
        except gate.ContractError:
            count += 1
        else:
            raise gate.ContractError('Model JSON receipt corruption was accepted')

    report = gate.checked_json(REPORT.read_text())
    for key in report:
        broken = copy.deepcopy(report)
        broken[key] = None
        reject(lambda: validate_report(broken))
    rows = gate.checked_json(OUTCOMES.read_text())
    for key, replacement in [('equal', 1), ('name', 'wrong'), ('original', None),
                              ('candidate', {'ok': True, 'value': {'invented': 1}})]:
        broken = copy.deepcopy(rows)
        broken[0][key] = replacement
        reject(lambda: validate_outcomes(broken, cases))
    reject(lambda: validate_outcomes(rows[:-1], cases))
    reject(lambda: compare(cases, expected, expected[:-1]))
    changed = copy.deepcopy(expected)
    changed[0] = {'ok': True, 'value': {'invented': 1}}
    reject(lambda: compare(cases, expected, changed))
    with tempfile.TemporaryDirectory(prefix='teaql_model_json_receipt_controls_') as directory:
        owned = Path(directory)
        marker = owned / 'executed'
        candidate = owned / 'candidate'
        candidate.write_text('#!/bin/sh\ntouch "' + str(marker) + '"\n')
        candidate.chmod(0o700)
        report['disposable_outputs_removed'] = False
        invalid = owned / 'invalid.json'
        invalid.write_text(json.dumps(report, indent=2) + '\n')
        result = subprocess.run([sys.executable, '-B', *(['-O'] if sys.flags.optimize else []),
                                 str(Path(__file__)), '--reference-report', str(invalid),
                                 '--cpp', str(candidate)], text=True, capture_output=True)
        require(result.returncode != 0 and not marker.exists(),
                'Invalid original JSON receipt started a candidate')
        count += 1
    require(not owned.exists(), 'Consumed JSON control outputs survived')
    return count


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference-report', type=Path, default=REPORT)
    parser.add_argument('--cpp', type=Path)
    parser.add_argument('--controls', action='store_true')
    args = parser.parse_args()
    cases, expected = original(args.reference_report)
    if args.controls:
        print(json.dumps({'valid_observations': len(expected),
                          'imported_corruptions_rejected': controls(cases, expected),
                          'optimized': bool(sys.flags.optimize)}))
        return
    require(args.cpp is not None, 'A current model JSON candidate is required')
    actual = gate.run_probe([str(args.cpp.resolve()), 'probe'], cases)
    compare(cases, expected, actual)
    print(json.dumps({'matched': len(cases), 'optimized': bool(sys.flags.optimize)}))


if __name__ == '__main__':
    main()
