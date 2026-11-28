"""Literal typed-checker and policy-value operations shared by both runtimes."""
import json
from pathlib import Path
from finalized_consumers_inputs import ROOT, require, digest, strict_json

REFERENCE = ROOT / '.reference/teaql_rs_8_2_0'
COMMIT = 'ebbc6c3ef3f241e4f35f4db997944fe31853cc51'
CORPUS = ROOT / 'tests/parity/finalized_consumers_corpus_8_2_0.json'


def corpus():
    rows = []
    for present, name in [(False, None), (True, None), (True, 'before'),
                          (True, ''), (True, 'Café 学校')]:
        for action in ['keep', 'fix', 'reject', 'throw']:
            for indexed in [False, True]:
                for effective in [None, False, True]:
                    rows.append({'id': len(rows), 'kind': 'checker', 'present': present,
                                 'value': name, 'action': action, 'indexed': indexed,
                                 'effective': effective})
    for operation in ['Create', 'Update', 'Delete', 'Recover']:
        for indexed in [False, True]:
            for present, name in [(False, None), (True, None), (True, 'before')]:
                rows.append({'id': len(rows), 'kind': 'plan', 'operation': operation,
                             'indexed': indexed, 'present': present, 'value': name})
    return rows


def validate_corpus(value):
    require(json.dumps(value, sort_keys=True, ensure_ascii=False) ==
            json.dumps(corpus(), sort_keys=True, ensure_ascii=False),
            'Finalized-consumer corpus differs from literal, typed operations')
    return value


if __name__ == '__main__':
    require(not CORPUS.exists(), 'Frozen corpora are immutable')
    CORPUS.write_text(json.dumps(corpus(), indent=2, ensure_ascii=False) + '\n')
