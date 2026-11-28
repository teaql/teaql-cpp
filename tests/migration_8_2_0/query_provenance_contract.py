"""Exact query diagnostics and original private cache-key component observations."""
import argparse
import gzip
import json
from pathlib import Path
import subprocess
import sys

from query_provenance_inputs import ROOT, BASE, digest, require, strict_json

COMMIT = 'ebbc6c3ef3f241e4f35f4db997944fe31853cc51'
CORPUS = ROOT / 'tests/parity/query_provenance_corpus_8_2_0.json'
FIXTURE = ROOT / 'tests/parity/query_provenance_8_2_0_original.rs'
ORIGINAL = BASE / 'query_provenance_original'


def corpus():
    rows = []
    def add(**changes):
        row = dict(id=len(rows), shape='plain', scope='none', navigation=False,
                   clear=False, namespace='query', user=None, root=None, offset=9)
        row.update(changes)
        rows.append(row)
    for shape in ['plain', 'expression', 'nested', 'facets', 'dynamic_all', 'dynamic_fields']:
        for scope in ['none', 'root', 'child', 'sibling']:
            for navigation in [False, True]:
                for clear in [False, True]:
                    add(shape=shape, scope=scope, navigation=navigation, clear=clear)
    for namespace in ['', 'A::B', '学校\n"']:
        for user in [None, '', 'actor', '用户']:
            for root in [None, {'entity_type':'School', 'id':0},
                         {'entity_type':'Other', 'id':18446744073709551615}]:
                add(shape='expression', scope='child', navigation=True,
                    namespace=namespace, user=user, root=root)
    for offset in [0, 1, 18446744073709551615]:
        add(shape='nested', scope='root', offset=offset)
    return rows


def validate_corpus(value):
    require(json.dumps(value,sort_keys=True,allow_nan=False) == json.dumps(corpus(),sort_keys=True,allow_nan=False), 'Literal query provenance corpus differs')
    return value


def reference_hashes():
    reference = ROOT / '.reference/teaql_rs_8_2_0'
    files = subprocess.check_output(['git', '-C', str(reference), 'ls-files'], text=True).splitlines()
    return {name: digest(reference / name) for name in files
            if name.endswith(('.rs', 'Cargo.toml', 'Cargo.lock'))}


def validate_results(rows, cases):
    require(type(rows) is list and len(rows) == len(cases), 'Incomplete query observations')
    fields = {'id','debug','pretty','hex','canonical','aggregation','continuous','id_set',
              'before_clear','copy_before_clear','same_scope','sibling_same_scope'}
    for row, case in zip(rows, cases, strict=True):
        require(type(row) is dict and set(row) == fields and type(row['id']) is int
                and row['id'] == case['id'], 'Query observation identity/schema differs')
        for key in fields - {'id','same_scope','sibling_same_scope'}:
            require(type(row[key]) is str and row[key], 'Missing complete raw query observation')
        require(row['debug'].startswith('SelectQuery { provenance: ')
                and row['pretty'].startswith('SelectQuery {\n    provenance: '),
                'Complete provenance diagnostics are required')
        require(type(row['same_scope']) is bool and type(row['sibling_same_scope']) is bool,
                'Request identity observations must be Boolean')
        require(row['same_scope'] is (case['scope'] != 'none')
                and row['sibling_same_scope'] is False, 'Clone/sibling scope identities differ')
        for key, prefix in [('continuous','teaql:continuous-page:v1:'), ('id_set','teaql:id-set:v1:')]:
            require(row[key].startswith(prefix) and len(row[key]) == len(prefix) + 16
                    and all(c in '0123456789abcdef' for c in row[key][len(prefix):]),
                    'Complete key encoding differs')
    return rows


def expected():
    report = strict_json((ORIGINAL / 'report.json').read_text())
    require(report['exit_code'] == 0 and report['runtime_commit'] == COMMIT
            and report['source_sha256'] == reference_hashes()
            and report['fixture_sha256'] == digest(FIXTURE)
            and report['corpus_sha256'] == digest(CORPUS)
            and report['runner_sha256'] == digest(ROOT / 'tests/migration_8_2_0/run_query_provenance_original.py')
            and report['contract_sha256'] == digest(Path(__file__))
            and report['original_inputs_unchanged'] and report['disposable_outputs_removed']
            and report['probe_lock_unchanged'] and report['reference_still_clean'],
            'Original query provenance/cleanup receipt differs')
    require(all(command['exit_code'] == 0 for command in report['commands'])
            and digest(ORIGINAL / 'observations.json.gz') == report['observations_sha256'],
            'Original query execution/output identity differs')
    return validate_results(strict_json(gzip.decompress((ORIGINAL / 'observations.json.gz').read_bytes()).decode()),
                            validate_corpus(strict_json(CORPUS.read_text())))


def compare(rows, reference):
    validate_results(rows, validate_corpus(strict_json(CORPUS.read_text())))
    for actual, original in zip(rows, reference, strict=True):
        for key in original:
            require(actual[key] == original[key], 'Query observation differs: case ' + str(actual['id']) + '/' + key)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cpp', type=Path, required=True)
    parser.add_argument('--output-directory', type=Path)
    args = parser.parse_args()
    reference = expected()
    cases = validate_corpus(strict_json(CORPUS.read_text()))
    result = subprocess.run([str(args.cpp.resolve())], input=''.join(json.dumps(row) + '\n' for row in cases),
                            text=True, capture_output=True, timeout=180)
    if args.output_directory:
        args.output_directory.mkdir(parents=True, exist_ok=False)
        (args.output_directory / 'stdout.ndjson.gz').write_bytes(gzip.compress(result.stdout.encode(), mtime=0))
        (args.output_directory / 'stderr.log').write_text(result.stderr)
        (args.output_directory / 'run.json').write_text(json.dumps({'exit_code':result.returncode,
            'binary_sha256':digest(args.cpp), 'reference_report_sha256':digest(ORIGINAL / 'report.json')}, indent=2) + '\n')
    require(result.returncode == 0 and not result.stderr, 'Candidate query execution failed')
    compare([strict_json(line) for line in result.stdout.splitlines()], reference)
    print(json.dumps({'matched':len(cases), 'optimized':bool(sys.flags.optimize)}))


if __name__ == '__main__':
    main()
