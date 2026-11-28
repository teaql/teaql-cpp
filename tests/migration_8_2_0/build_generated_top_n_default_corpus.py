"""Retain the explicit-threshold matrix and add the provider-default branch."""
import hashlib
import itertools
import json
from pathlib import Path

from build_generated_top_n_corpus import make_corpus as explicit_corpus

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / 'tests/parity/generated_top_n_default_corpus_8_2_0.json'


def make_corpus():
    cases = explicit_corpus()['cases']
    keys = ['parent_limit', 'child_offset', 'child_limit', 'include_deleted',
        'logging', 'nested', 'minimal', 'after_purpose', 'empty_parents']
    additional = [dict(id=f'top_n_default_{index:04d}',
        input=dict(threshold=None, **dict(zip(keys, values))))
        for index, values in enumerate(itertools.product(
            [1, 2], [0, 1], [0, 1, 2], *[[False, True] for _ in range(6)]))]
    if len(cases) != 3072 or len(additional) != 768:
        raise ValueError('Retain explicit thresholds and every provider-default combination')
    return dict(schema='teaql.cpp.generated_top_n_default_cases.v1', cases=cases + additional)


def main():
    raw = (json.dumps(make_corpus(), indent=2) + '\n').encode()
    if OUTPUT.exists() and OUTPUT.read_bytes() != raw:
        raise ValueError('Preserve the complete retained/default Top-N inputs')
    OUTPUT.write_bytes(raw)
    print(json.dumps(dict(cases=3840, retained=3072, added=768, bytes=len(raw),
        sha256=hashlib.sha256(raw).hexdigest())))


if __name__ == '__main__':
    main()
