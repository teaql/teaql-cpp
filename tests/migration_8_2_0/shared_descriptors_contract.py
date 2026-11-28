"""Exact current descriptor observations against complete locked Rust crates."""
import argparse
import gzip
import json
from pathlib import Path
import subprocess
import shared_descriptors_inputs as c

ORIGINAL = c.ROOT / 'measurements/migration/2026_11_23_rust_8_2_0/shared_descriptors_original'
REPORT_SHA256 = '72324016d04b1df9d0b8d5e0a2b7fcdbcbddc52adc71f7faa12f380c0c9f49a5'


def validate_state(value):
    c.require(type(value) is dict and set(value) == {'states','shared','roots'}, 'Descriptor state schema differs')
    c.require(type(value['states']) is list and len(value['states']) == 3, 'Three handles must be observed')
    for entry in value['states']:
        if entry is None:
            continue
        c.require(type(entry) is dict and set(entry) == {'debug','pretty','name_lookup','root','writable'},
                  'Descriptor observation differs')
        c.require(all(type(entry[key]) is str for key in ['debug','pretty','root']) and
                  (entry['name_lookup'] is None or type(entry['name_lookup']) is str), 'Raw metadata diagnostics must remain strings')
        c.require(type(entry['writable']) is list and all(type(name) is str for name in entry['writable']),
                  'Writable field names differ')
    for name in ['shared','roots']:
        matrix = value[name]
        c.require(type(matrix) is list and len(matrix) == 3 and all(type(row) is list and len(row) == 3 and
                  all(cell is None or type(cell) is bool for cell in row) for row in matrix), 'Storage identity matrix differs')


def validate_results(rows, cases):
    c.require(type(rows) is list and len(rows) == len(cases), 'Descriptor sequence count differs')
    for case, row in zip(cases, rows, strict=True):
        c.require(type(row) is dict and set(row) == {'id','before','steps'} and type(row['id']) is int and
                  row['id'] == case['id'], 'Descriptor sequence identity differs')
        validate_state(row['before'])
        c.require(type(row['steps']) is list and len(row['steps']) == len(case['actions']), 'Descriptor step count differs')
        for step in row['steps']:
            c.require(type(step) is dict and set(step) == {'result','state'}, 'Descriptor step schema differs')
            result = step['result']
            c.require(result is None or (type(result) is dict and set(result) == {'panic'} and
                      type(result['panic']) is str), 'Descriptor error schema differs')
            validate_state(step['state'])
    return rows


def original(directory=ORIGINAL):
    c.require(c.digest(directory / 'report.json') == REPORT_SHA256, 'Original descriptor receipt changed')
    report = c.strict_json((directory / 'report.json').read_text())
    c.require(report['status'] == 'passed' and report['exit_code'] == 0 and report['runtime_commit'] == c.COMMIT and
              report['sources_unchanged'] is True and report['probe_lock_unchanged'] is True and
              report['owned_directory_removed'] is True, 'Original descriptor run incomplete')
    for name, sha in report['artifacts'].items():
        c.require(Path(name).name == name and c.digest(directory / name) == sha, 'Original artifact changed: ' + name)
    for name, sha in report['source_sha256'].items():
        path = (c.REFERENCE / name).resolve()
        c.require(path.is_relative_to(c.REFERENCE.resolve()) and c.digest(path) == sha, 'Locked source changed: ' + name)
    for path, key in [(c.CORPUS,'corpus_sha256'),(Path(c.__file__),'inputs_sha256'),
                      (c.ROOT / 'tests/parity/shared_descriptors_8_2_0_original.rs','fixture_sha256'),
                      (c.ROOT / 'tests/migration_8_2_0/run_shared_descriptors_original.py','runner_sha256')]:
        c.require(c.digest(path) == report[key], 'Descriptor reference observer changed: ' + str(path))
    c.require(len(report['commands']) == 3 and all(row['exit_code'] == 0 for row in report['commands']),
              'Original commands did not all succeed')
    tests = (directory / 'unchanged_tests.log').read_text()
    c.require('1 passed; 0 failed; 0 ignored' in tests and '3 passed; 0 failed; 0 ignored' in tests,
              'Four unchanged original descriptor tests did not execute')
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    rows = validate_results(c.strict_json(gzip.decompress((directory / 'observations.json.gz').read_bytes()).decode()), cases)
    c.require(report['case_count'] == len(cases) == 67 and report['step_count'] == sum(len(row['steps']) for row in rows) == 281,
              'Original descriptor counts differ')
    return rows


def compare(actual, expected):
    validate_results(actual, c.validate_corpus(c.strict_json(c.CORPUS.read_text())))
    c.require(actual == expected, 'Descriptor observations differ from locked Rust 8.2.0')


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
                            text=True, capture_output=True, timeout=120, check=False)
    report = {'command':command,'binary_sha256':c.digest(binary),'reference_report_sha256':REPORT_SHA256,
              'corpus_sha256':c.digest(c.CORPUS),'contract_sha256':c.digest(Path(__file__)),
              'exit_code':result.returncode,'status':'failed'}
    try:
        c.require(result.returncode == 0 and not result.stderr, 'Candidate descriptor execution failed')
        actual = [c.strict_json(line) for line in result.stdout.splitlines()]
        compare(actual, expected)
        report.update(status='passed',case_count=len(actual),step_count=sum(len(row['steps']) for row in actual))
        print('67 descriptor sequences / 281 steps match locked Rust 8.2.0')
    finally:
        if args.output_directory:
            args.output_directory.mkdir(parents=True, exist_ok=True)
            (args.output_directory / 'stdout.ndjson.gz').write_bytes(gzip.compress(result.stdout.encode(),mtime=0))
            (args.output_directory / 'stderr.log').write_text(result.stderr)
            (args.output_directory / 'report.json').write_text(json.dumps(report,indent=2)+'\n')


if __name__ == '__main__':
    main()
