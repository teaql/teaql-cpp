"""Run an application-owned graph test and compare its complete observations."""
import argparse
import json
import os
from pathlib import Path
import subprocess


def require(condition, message):
    if not condition:
        raise ValueError(message)


def strict_json(data):
    def unique(pairs):
        result = {}
        for key, value in pairs:
            require(key not in result, 'Duplicate JSON member: ' + key)
            result[key] = value
        return result

    def invalid_constant(value):
        raise ValueError('Non-finite JSON number: ' + value)

    return json.loads(data, object_pairs_hook=unique, parse_constant=invalid_constant)


def canonical(value):
    # JSON spelling distinguishes bool/int and int/float, unlike Python equality.
    return json.dumps(value, sort_keys=True, ensure_ascii=False, allow_nan=False,
                      separators=(',', ':'))


def validate_observation(value, corpus_text):
    corpus = strict_json(corpus_text)
    require(type(corpus) is dict
            and corpus.get('schema') == 'teaql.cpp.generated_graph_save_cases.v1'
            and type(corpus.get('cases')) is list and len(corpus['cases']) == 12,
            'Require the complete twelve-case graph corpus')
    require(type(value) is dict and set(value) == {'input', 'cases'}
            and type(value['input']) is str and value['input'] == corpus_text
            and type(value['cases']) is list
            and [row.get('id') for row in value['cases'] if type(row) is dict]
            == [row['id'] for row in corpus['cases']]
            and len(value['cases']) == len(corpus['cases']),
            'Require every graph observation in original corpus order')
    for row in value['cases']:
        require(set(row) == {'id', 'outcome', 'checks', 'resolutions', 'plans',
                             'audits', 'fixEvidence', 'stored'}
                and type(row['outcome']) is dict and type(row['stored']) is dict
                and all(type(row[key]) is list for key in
                        ['checks', 'resolutions', 'plans', 'audits', 'fixEvidence']),
                'Retain complete outcomes, callbacks, plans, audits, Fix evidence and storage')
    canonical(value)


def compare_observations(actual, expected, corpus_text):
    validate_observation(actual, corpus_text)
    validate_observation(expected, corpus_text)
    require(canonical(actual) == canonical(expected),
            'Complete graph observations differ from the original-qualified baseline')


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for name in ['binary', 'corpus', 'expected', 'output']:
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--validate-only', action='store_true')
    args = parser.parse_args()
    corpus_text = args.corpus.read_text()
    expected = strict_json(args.expected.read_bytes())
    validate_observation(expected, corpus_text)
    if args.validate_only:
        print('Validated complete graph baseline; no execution claimed')
        return
    args.output.unlink(missing_ok=True)
    result = subprocess.run([str(args.binary.resolve())], capture_output=True,
        env=dict(os.environ, TEAQL_GENERATED_GRAPH_SAVE_CASES=str(args.corpus.resolve())),
        timeout=180, check=False)
    require(result.returncode == 0,
            'Graph executable failed: ' + result.stderr.decode(errors='replace'))
    actual = strict_json(result.stdout)
    compare_observations(actual, expected, corpus_text)
    args.output.write_bytes(result.stdout)
    print('Passed all twelve complete graph observations')


if __name__ == '__main__':
    main()
