"""Compare complete current observations against the locked runtime's own types."""
import argparse
import copy
import gzip
import json
from pathlib import Path
import re
import subprocess
import finalized_consumers_corpus as c

ORIGINAL = c.ROOT / 'measurements/migration/2026_11_23_rust_8_2_0/finalized_consumers_original'
REPORT_SHA256 = '6a58fb5507f2607cf69572088faba9acee5ace7359763fb13b43c341e3f508b2'


def validate_results(rows, cases):
    c.require(type(rows) is list and len(rows) == len(cases), 'Observation count differs')
    for row, case in zip(rows, cases, strict=True):
        common = {'id', 'debug', 'pretty', 'bound'}
        keys = common if case['kind'] == 'plan' else common | {
            'fixes', 'checks', 'finalized', 'finalized_bound', 'panic', 'results'}
        c.require(type(row) is dict and set(row) == keys and type(row['id']) is int and
                  row['id'] == case['id'], 'Observation identity/schema differs')
        c.require(type(row['debug']) is str and type(row['pretty']) is str and
                  type(row['bound']) is bool, 'Raw diagnostics or symbol binding differ')
        if case['kind'] == 'plan':
            continue
        c.require(all(type(row[key]) is int and row[key] >= 0 for key in
                      ['fixes', 'checks', 'finalized']) and type(row['finalized_bound']) is bool,
                  'Callback counters/binding differ')
        c.require(row['panic'] is None or type(row['panic']) is str, 'Exception observation differs')
        c.require(type(row['results']) is list, 'Checker result list differs')
        for finding in row['results']:
            c.require(type(finding) is dict and set(finding) == {'rule', 'path', 'message'} and
                      type(finding['rule']) is str and type(finding['path']) is str and
                      (finding['message'] is None or type(finding['message']) is str),
                      'Raw checker finding differs')
    return rows


def original(directory=ORIGINAL):
    c.require(c.digest(directory / 'report.json') == REPORT_SHA256, 'Original receipt changed')
    report = c.strict_json((directory / 'report.json').read_text())
    c.require(report['status'] == 'passed' and report['exit_code'] == 0 and
              report['runtime_commit'] == c.COMMIT and report['sources_unchanged'] is True and
              report['probe_lock_unchanged'] is True and report['owned_directory_removed'] is True,
              'Original execution incomplete')
    for name, sha in report['artifacts'].items():
        c.require(Path(name).name == name and c.digest(directory / name) == sha,
                  'Original artifact changed: ' + name)
    for name, sha in report['source_sha256'].items():
        path = (c.REFERENCE / name).resolve()
        c.require(path.is_relative_to(c.REFERENCE.resolve()) and c.digest(path) == sha,
                  'Locked source changed: ' + name)
    for path, key in [(c.CORPUS, 'corpus_sha256'), (Path(c.__file__), 'inputs_sha256'),
                      (c.ROOT / 'tests/migration_8_2_0/finalized_consumers_inputs.py', 'ownership_inputs_sha256'),
                      (c.ROOT / 'tests/parity/finalized_consumers_8_2_0_original.rs', 'fixture_sha256'),
                      (c.ROOT / 'tests/migration_8_2_0/run_finalized_consumers_original.py', 'runner_sha256')]:
        c.require(c.digest(path) == report[key], 'Original observer input changed: ' + str(path))
    c.require(len(report['commands']) == 3 and all(row['exit_code'] == 0 for row in report['commands']),
              'Original commands did not all succeed')
    tests = (directory / 'unchanged_tests.log').read_text()
    counts = re.findall(r'test result: ok\. (\d+) passed; 0 failed; 0 ignored;', tests)
    c.require(sorted(map(int, counts)) == [9, 15], 'All 24 unchanged original tests must execute')
    startup = ('TeaQL telemetry: supported, disabled. Enable full masked diagnostics with '
               'TEAQL_TELEMETRY_ENABLED=true TEAQL_TELEMETRY_SERVICE_NAME=<application-name> '
               'TEAQL_TELEMETRY_OTLP_ENDPOINT=<collector-url>\n')
    c.require(report['expected_process_stderr'] == startup and
              (directory / 'stderr.log').read_text() == startup,
              'Exact original process startup evidence differs')
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    rows = validate_results(c.strict_json(gzip.decompress((directory / 'observations.json.gz').read_bytes()).decode()), cases)
    c.require(report['case_count'] == len(cases) == 144, 'Original case count differs')
    return rows


PANIC_RESTORATION_CASES = [20, 23, 42, 44, 45, 47, 66, 68, 69, 71, 90, 92, 93, 95,
                           114, 116, 117, 119]


def cpp_expectations(expected):
    """Retain the prior C++ exception guarantee using original keep observations."""
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    actual_cases = [index for index, row in enumerate(expected) if row.get('panic') is not None]
    c.require(actual_cases == PANIC_RESTORATION_CASES, 'Original panic/restoration scope changed')
    output = copy.deepcopy(expected)
    for index in actual_cases:
        case = cases[index]
        matches = [row['id'] for row in cases if row['kind'] == 'checker' and
                   row['action'] == 'keep' and all(row[key] == case[key] for key in
                   ['indexed', 'present', 'value', 'effective'])]
        c.require(len(matches) == 1 and expected[index]['panic'] == 'Customer Fix failed' and
                  expected[index]['debug'] == 'EntityValues(MutationValues(Named({})))' and
                  expected[index]['bound'] is False and expected[index]['checks'] == 0 and
                  expected[index]['finalized'] == 0, 'Original panic evidence differs')
        for key in ['debug', 'pretty', 'bound']:
            output[index][key] = expected[matches[0]][key]
    return output


def compare(actual, expected):
    validate_results(actual, c.validate_corpus(c.strict_json(c.CORPUS.read_text())))
    c.require(actual == cpp_expectations(expected),
              'Finalized-consumer observations differ from the exact source/exception contract')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cpp', type=Path, required=True)
    parser.add_argument('--output-directory', type=Path)
    args = parser.parse_args()
    if args.output_directory:
        c.require(not args.output_directory.exists(), 'Candidate receipts are immutable')
    expected = original()
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    binary = args.cpp.resolve()
    result = subprocess.run([str(binary)], input=''.join(json.dumps(case) + '\n' for case in cases),
                            text=True, capture_output=True, timeout=120, check=False)
    report = {'command': [str(binary)], 'binary_sha256': c.digest(binary),
              'reference_report_sha256': REPORT_SHA256, 'corpus_sha256': c.digest(c.CORPUS),
              'contract_sha256': c.digest(Path(__file__)), 'exit_code': result.returncode,
              'status': 'failed'}
    try:
        c.require(result.returncode == 0 and not result.stderr, 'Candidate execution failed')
        actual = [c.strict_json(line) for line in result.stdout.splitlines()]
        compare(actual, expected)
        report.update(status='passed', case_count=len(actual), exact_observations=126,
                      retained_cpp_exception_restoration_cases=PANIC_RESTORATION_CASES)
        print('126 exact typed-checker/policy observations; 18 retained C++ exception restorations')
    finally:
        if args.output_directory:
            c.require(not args.output_directory.exists(), 'Candidate receipts are immutable')
            args.output_directory.mkdir(parents=True)
            (args.output_directory / 'stdout.ndjson.gz').write_bytes(gzip.compress(result.stdout.encode(), mtime=0))
            (args.output_directory / 'stderr.log').write_text(result.stderr)
            (args.output_directory / 'report.json').write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
