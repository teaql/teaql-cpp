"""Compare actual runtime observations with immutable locked Rust receipts."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import subprocess
import indexed_ledger_inputs as c

ORIGINAL = c.ROOT / 'measurements/migration/2026_11_23_rust_8_2_0/indexed_ledger_original'
REPORT_SHA256 = '2534d88d63bb2379614befa82ca183772ecab8cc022f9667a425f883db0ea6a2'


def validate_results(rows, cases):
    c.require(type(rows) is list and len(rows) == len(cases), 'Observation count differs')
    for case, row in zip(cases, rows, strict=True):
        c.require(type(row) is dict and set(row) == {'id', 'steps'} and
                  type(row['id']) is int and row['id'] == case['id'], 'Sequence identity differs')
        c.require(type(row['steps']) is list and len(row['steps']) == len(case['actions']),
                  'Step count differs')
        for step in row['steps']:
            expected = {'result', 'states'} if case['kind'] == 'ledger' else {'result', 'registry'}
            c.require(type(step) is dict and set(step) == expected, 'Step schema differs')
            if case['kind'] == 'ledger':
                c.require(type(step['states']) is list and len(step['states']) == 2,
                          'Both independent states must be observed')
                for state in step['states']:
                    c.require(type(state) is dict and set(state) ==
                              {'changes', 'pretty', 'owners', 'new', 'deleted', 'recovered'},
                              'Ledger state schema differs')
                    c.require(type(state['changes']) is str and type(state['pretty']) is str,
                              'Raw and pretty diagnostics must remain strings')
                    for key in ['owners', 'new', 'deleted', 'recovered']:
                        c.require(type(state[key]) is list, 'Ledger ownership/lifecycle list differs')
            else:
                registry = step['registry']
                c.require(type(registry) is dict and set(registry) == {'named', 'indexed'} and
                          type(registry['named']) is list and len(registry['named']) == 3 and
                          type(registry['indexed']) is list and len(registry['indexed']) == 6,
                          'Named/indexed registry shape differs')
    return rows


def original(directory=ORIGINAL):
    c.require(c.digest(directory / 'report.json') == REPORT_SHA256, 'Original receipt changed')
    report = c.strict_json((directory / 'report.json').read_text())
    c.require(report['status'] == 'passed' and report['exit_code'] == 0 and
              report['runtime_commit'] == c.COMMIT and report['sources_unchanged'] is True and
              report['probe_lock_unchanged'] is True and report['owned_directory_removed'] is True,
              'Original run was not qualified')
    for name, sha in report['artifacts'].items():
        c.require(Path(name).name == name and c.digest(directory / name) == sha,
                  'Original artifact changed: ' + name)
    for name, sha in report['source_sha256'].items():
        path = (c.REFERENCE / name).resolve()
        c.require(path.is_relative_to(c.REFERENCE.resolve()) and c.digest(path) == sha,
                  'Locked original source changed: ' + name)
    # The literal operation corpus is unchanged. Preserve the executed validator
    # while tightening its bool/integer acceptance in an exact source transition.
    parent = gzip.decompress((ORIGINAL.parent / 'indexed_ledger_original_inputs.py.gz').read_bytes())
    c.require(hashlib.sha256(parent).hexdigest() == report['inputs_sha256'],
              'The executed input validator preimage differs')
    previous = b"    require(value == corpus(), 'The literal ledger corpus differs')"
    replacement = (b"    require(json.dumps(value, sort_keys=True, allow_nan=False) ==\n"
                   b"            json.dumps(corpus(), sort_keys=True, allow_nan=False), 'The literal ledger corpus differs')")
    c.require(parent.count(previous) == 1 and parent.replace(previous, replacement) == Path(c.__file__).read_bytes(),
              'The active input validator is not the qualified exact replacement')
    for path, key in [(c.CORPUS, 'corpus_sha256'),
                      (c.ROOT / 'tests/parity/indexed_ledger_8_2_0_original.rs', 'fixture_sha256'),
                      (c.ROOT / 'tests/migration_8_2_0/run_indexed_ledger_original.py', 'runner_sha256')]:
        c.require(c.digest(path) == report[key], 'Original observer input changed: ' + str(path))
    c.require(all(row['exit_code'] == 0 for row in report['commands']) and
              len(report['commands']) == 3, 'Original commands were not all successful')
    tests = (directory / 'unchanged_tests.log').read_text()
    c.require('10 passed; 0 failed; 0 ignored' in tests, 'Unchanged test execution differs')
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    rows = validate_results(c.strict_json(gzip.decompress((directory / 'observations.json.gz').read_bytes()).decode()), cases)
    c.require(report['case_count'] == len(cases) == 176 and
              report['step_count'] == sum(len(row['steps']) for row in rows) == 728,
              'Original run count differs')
    return rows


def compare(actual, expected):
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    validate_results(actual, cases)
    c.require(actual == expected, 'C++ differs from the locked public operation observations')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cpp', type=Path, required=True)
    parser.add_argument('--output-directory', type=Path)
    args = parser.parse_args()
    expected = original()
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    binary = args.cpp.resolve()
    command = [str(binary)]
    result = subprocess.run(command, input=''.join(json.dumps(case) + '\n' for case in cases),
                            capture_output=True, text=True, timeout=120, check=False)
    report = {'command': command, 'binary_sha256': c.digest(binary), 'exit_code': result.returncode,
              'reference_report_sha256': REPORT_SHA256, 'corpus_sha256': c.digest(c.CORPUS),
              'contract_sha256': c.digest(Path(__file__)), 'status': 'failed'}
    try:
        c.require(result.returncode == 0 and result.stderr == '', 'Candidate execution failed')
        actual = [c.strict_json(line) for line in result.stdout.splitlines()]
        compare(actual, expected)
        report.update(status='passed', case_count=len(actual),
                      step_count=sum(len(row['steps']) for row in actual))
        print('176 sequences / 728 steps match locked Rust 8.2.0')
    finally:
        if args.output_directory:
            args.output_directory.mkdir(parents=True, exist_ok=True)
            (args.output_directory / 'stdout.ndjson.gz').write_bytes(gzip.compress(result.stdout.encode(), mtime=0))
            (args.output_directory / 'stderr.log').write_text(result.stderr)
            (args.output_directory / 'report.json').write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
