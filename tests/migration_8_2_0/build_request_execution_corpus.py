"""Retain every pagination input and add an explicit current hint/count matrix."""
import gzip
import hashlib
import itertools
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HISTORICAL = ROOT / 'tests/parity/pagination_convenience_5_0_6_cases.json.gz'
OUTPUT = ROOT / 'tests/parity/request_execution_corpus_8_2_0.json'


def make_corpus():
    historical = json.loads(gzip.decompress(HISTORICAL.read_bytes()))
    if len(historical['cases']) != 8448:
        raise ValueError('Require every retained pagination-convenience input')
    cases = [dict(id=f'pagination_{index:05d}', family='pagination', input=row['input'])
             for index, row in enumerate(historical['cases'])]
    for entity, minimal, count, optimization, geometry, missing in itertools.product(
            ['person', 'product', 'order', 'line'], [False, True],
            ['none', 'count', 'named', 'aggregate'], ['none', 'continuous', 'id_set'],
            [(0, 0), (0, 1), (1, 1), (2, 2), (2**64 - 1, 2)], [False, True]):
        offset, size = geometry
        cases.append(dict(id=f'hint_{len(cases) - 8448:04d}', family='hints', input=dict(
            entity=entity, minimal=minimal, count=count, optimization=optimization,
            max_ids=100, filters=['{}'], return_type='native', missing_table=missing,
            offset=offset, limit=size, mode='list', after_purpose=False,
            rounds=2, pagination=[dict(op='page_offset', number=offset, size=size)])))
    if len(cases) != 9408 or len({row['id'] for row in cases}) != len(cases):
        raise ValueError('Require the complete 8,448 + 960 ordered execution inputs')
    return dict(schema='teaql.cpp.request_execution_cases.v1',
        historical_inputs_sha256={str(HISTORICAL.relative_to(ROOT)):
            hashlib.sha256(HISTORICAL.read_bytes()).hexdigest()},
        page_disposition='count().page_offset(offset, limit).execute_for_list(context)',
        cases=cases)


def main():
    encoded = (json.dumps(make_corpus(), ensure_ascii=False, indent=2) + '\n').encode()
    if OUTPUT.exists() and OUTPUT.read_bytes() != encoded:
        raise ValueError('Preserve already published execution inputs')
    OUTPUT.write_bytes(encoded)
    print(json.dumps(dict(cases=9408, sha256=hashlib.sha256(encoded).hexdigest(),
                         bytes=len(encoded))))


if __name__ == '__main__':
    main()
