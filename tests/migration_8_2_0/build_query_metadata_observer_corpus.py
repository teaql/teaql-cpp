"""Declare the complete bounded current metadata-observer matrix."""
import hashlib
import itertools
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / 'tests/parity/query_metadata_observer_corpus_8_2_0.json'


def make_corpus():
    cases = [dict(id=f'metadata_{index:03d}', input=dict(mode=mode, logging=logging,
        callback=callback, population=population, second_clone=second_clone))
        for index, (mode, logging, callback, population, second_clone) in enumerate(
            itertools.product(['list', 'count', 'stream_full', 'stream_one'],
                [False, True], ['none', 'record', 'panic'],
                ['normal', 'empty', 'missing'], [False, True]))]
    if len(cases) != 144:
        raise ValueError('Require the complete observer matrix')
    return dict(schema='teaql.cpp.query_metadata_observer_cases.v1', cases=cases)


def main():
    raw = (json.dumps(make_corpus(), indent=2) + '\n').encode()
    if OUTPUT.exists() and OUTPUT.read_bytes() != raw:
        raise ValueError('Preserve published metadata observer inputs')
    OUTPUT.write_bytes(raw)
    print(json.dumps(dict(cases=144, bytes=len(raw), sha256=hashlib.sha256(raw).hexdigest())))


if __name__ == '__main__':
    main()
