"""Declare every bounded generated per-parent Top-N combination."""
import hashlib
import itertools
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / 'tests/parity/generated_top_n_corpus_8_2_0.json'


def make_corpus():
    keys = ['threshold', 'parent_limit', 'child_offset', 'child_limit',
        'include_deleted', 'logging', 'nested', 'minimal', 'after_purpose', 'empty_parents']
    cases = [dict(id=f'top_n_{index:04d}', input=dict(zip(keys, values)))
        for index, values in enumerate(itertools.product(
            [0, 1, 2, 32], [1, 2], [0, 1], [0, 1, 2],
            *[[False, True] for _ in range(6)]))]
    if len(cases) != 3072:
        raise ValueError('Require every declared Top-N combination')
    return dict(schema='teaql.cpp.generated_top_n_cases.v1', cases=cases)


def main():
    raw = (json.dumps(make_corpus(), indent=2) + '\n').encode()
    if OUTPUT.exists() and OUTPUT.read_bytes() != raw:
        raise ValueError('Preserve retained generated Top-N inputs')
    OUTPUT.write_bytes(raw)
    print(json.dumps(dict(cases=3072, bytes=len(raw), sha256=hashlib.sha256(raw).hexdigest())))


if __name__ == '__main__':
    main()
