"""Compare every storage state with complete unchanged locked-crate evidence."""
import argparse
import gzip
import json
from pathlib import Path
import re
import subprocess
import tempfile
import indexed_mutation_values_inputs as c

ROOT = c.ROOT
B = ROOT / 'measurements/migration/2026_11_23_rust_8_2_0'
ORIGINAL = B / 'indexed_mutation_values_original'
ORIGINAL_REPORT_SHA256 = 'a2bee603254b9e579a02963ef7e570a989cc03fb110b12e84fbfbaceaeae01a2'


def same(left, right):
    return json.dumps(left, sort_keys=True, ensure_ascii=False) == json.dumps(right, sort_keys=True, ensure_ascii=False)


def validate_original(report, directory, cases):
    directory = Path(directory)
    c.require(directory.resolve() == ORIGINAL.resolve(), 'Use the complete original evidence directory')
    c.require(c.digest(directory / 'report.json') == ORIGINAL_REPORT_SHA256 and
              same(report, c.strict_json((directory / 'report.json').read_text())), 'The complete original receipt must remain unchanged')
    c.require(type(report) is dict and report.get('schema') == 'teaql.cpp.indexed_mutation_values_original.v1'
              and report.get('status') == 'passed' and type(report.get('exit_code')) is int and report['exit_code'] == 0,
              'Successful original execution required')
    c.require(report.get('runtime_commit') == c.COMMIT and report.get('corpus_sha256') == c.digest(c.CORPUS)
              and report.get('inputs_sha256') == c.digest(Path(c.__file__))
              and report.get('runner_sha256') == c.digest(ROOT / 'tests/migration_8_2_0/run_indexed_mutation_values_original.py')
              and report.get('fixture_sha256') == c.digest(ROOT / 'tests/parity/indexed_mutation_values_8_2_0_original.rs'),
              'Observer, canonical inputs or locked source identities differ')
    names = subprocess.check_output(['git', '-C', str(c.REFERENCE), 'ls-files', '*.rs', 'Cargo.toml', '**/Cargo.toml', 'Cargo.lock', '**/Cargo.lock'], text=True).splitlines()
    c.require(report.get('source_sha256') == {name: c.digest(c.REFERENCE / name) for name in names}
              and subprocess.check_output(['git', '-C', str(c.REFERENCE), 'rev-parse', 'HEAD'], text=True).strip() == c.COMMIT
              and subprocess.check_output(['git', '-C', str(c.REFERENCE), 'status', '--porcelain'], text=True) == '',
              'Every original crate input must remain exact and clean')
    c.require(all(report.get(name) is True for name in ['sources_unchanged', 'probe_lock_unchanged', 'owned_directory_removed'])
              and report.get('whole_stage_complete') is False and report.get('case_count') == len(cases)
              and report.get('step_count') == sum(len(case['actions']) for case in cases), 'Complete execution and cleanup required')
    owned = Path(report.get('owned_directory', ''))
    c.require(owned.is_absolute() and owned.parent == Path(tempfile.gettempdir())
              and re.fullmatch('teaql_indexed_mutation_values_original_[a-zA-Z0-9_]+', owned.name)
              and not owned.exists() and type(report.get('owned_bytes_removed')) is int and report['owned_bytes_removed'] > 0,
              'Owned disposable crate outputs must be removed')
    commands = report.get('commands')
    c.require(type(commands) is list and len(commands) == 2 and all(type(row.get('exit_code')) is int and row['exit_code'] == 0 for row in commands)
              and commands[0].get('command') == ['cargo', 'build', '--manifest-path', str(owned / 'probe/Cargo.toml'), '--locked', '--offline', '-j', '4']
              and commands[1].get('command') == [str(owned / 'target/debug/inheritance-save-example')], 'Compile must succeed before exact original execution')
    artifacts = report.get('artifacts')
    wanted = {'Cargo.toml.gz', 'Cargo.lock.gz', 'src_main.rs.gz', 'build.log', 'stdout.ndjson.gz', 'stderr.log', 'observations.json.gz'}
    c.require(type(artifacts) is dict and set(artifacts) == wanted and all(c.digest(directory / name) == sha for name, sha in artifacts.items()), 'Original retained artifacts differ')
    c.require(gzip.decompress((directory / 'src_main.rs.gz').read_bytes()) == (ROOT / 'tests/parity/indexed_mutation_values_8_2_0_original.rs').read_bytes()
              and (directory / 'stderr.log').read_text() == '', 'Original observer and stderr differ')
    original_lock = (c.REFERENCE / 'examples/inheritance-save/Cargo.lock').read_text()
    package = re.search(r'(?ms)^\[\[package\]\]\nname = "inheritance-save-example"\n.*?(?=^\[\[package\]\]|\Z)', original_lock)
    c.require(package is not None, 'The original standalone root is required')
    if ' "teaql-core",' not in package.group():
        changed = package.group().replace('dependencies = [\n', 'dependencies = [\n "teaql-core",\n')
        original_lock = original_lock[:package.start()] + changed + original_lock[package.end():]
    c.require(gzip.decompress((directory / 'Cargo.lock.gz').read_bytes()).decode() == original_lock, 'Only the already-locked root dependency may be added')
    observations = c.validate_results(c.strict_json(gzip.decompress((directory / 'observations.json.gz').read_bytes()).decode()), cases)
    raw = [c.strict_json(line) for line in gzip.decompress((directory / 'stdout.ndjson.gz').read_bytes()).decode().splitlines()]
    c.require(same(observations, raw), 'Parsed original results must retain complete raw output')
    return observations


def compare(actual, expected, cases):
    c.validate_results(actual, cases)
    c.validate_results(expected, cases)
    c.require(same(actual, expected), 'Complete indexed mutation observations differ from unchanged Rust')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cpp', type=Path, required=True)
    parser.add_argument('--corpus', type=Path, default=c.CORPUS)
    parser.add_argument('--expected', type=Path, default=ORIGINAL / 'observations.json.gz')
    parser.add_argument('--record-directory', type=Path)
    args = parser.parse_args()
    c.require(args.corpus.resolve() == c.CORPUS.resolve() and args.expected.resolve() == (ORIGINAL / 'observations.json.gz').resolve(),
              'Use the exact shared source-bound corpus and original artifact')
    cases = c.validate_corpus(c.strict_json(args.corpus.read_text()))
    report = c.strict_json((ORIGINAL / 'report.json').read_text())
    expected = validate_original(report, ORIGINAL, cases)
    program = args.cpp.resolve()
    c.require(program.is_file(), 'A linked candidate executable is required')
    result = subprocess.run([str(program)], text=True, capture_output=True,
        input=''.join(json.dumps(case) + '\n' for case in cases), timeout=180)
    c.require(result.returncode == 0 and result.stderr == '', 'Candidate execution must succeed without stderr')
    actual = [c.strict_json(line) for line in result.stdout.splitlines()]
    compare(actual, expected, cases)
    record = {'schema': 'teaql.cpp.indexed_mutation_values_comparison.v1', 'status': 'passed', 'exit_code': 0,
        'cases': len(cases), 'states': sum(len(case['actions']) for case in cases),
        'command': [str(program)], 'binary_sha256': c.digest(program), 'corpus_sha256': c.digest(c.CORPUS),
        'original_report_sha256': ORIGINAL_REPORT_SHA256, 'gate_sha256': c.digest(Path(__file__)),
        'inputs_sha256': c.digest(Path(c.__file__)), 'whole_stage_complete': False}
    if args.record_directory:
        directory = args.record_directory.resolve()
        directory.mkdir(parents=True, exist_ok=True)
        for name, data in [('stdout.ndjson.gz', result.stdout.encode()), ('observations.json.gz', (json.dumps(actual, indent=2) + '\n').encode())]:
            (directory / name).write_bytes(gzip.compress(data, mtime=0))
        record['artifacts'] = {name: c.digest(directory / name) for name in ['stdout.ndjson.gz', 'observations.json.gz']}
        (directory / 'report.json').write_text(json.dumps(record, indent=2) + '\n')
    print(json.dumps(record))


if __name__ == '__main__':
    main()
