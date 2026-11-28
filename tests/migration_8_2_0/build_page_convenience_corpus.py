"""Keep every retained page input and add a complete current page/count matrix."""
import hashlib
import itertools
import json
from pathlib import Path

from build_request_execution_corpus import make_corpus as request_corpus

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / 'tests/parity/page_convenience_corpus_8_2_0.json'


def make_corpus():
    current = request_corpus()
    cases = [dict(id='page_' + row['id'], family='page_historical', input=row['input'])
             for row in current['cases']
             if row['family'] == 'pagination' and row['input']['mode'] == 'page']
    if len(cases) != 1408:
        raise ValueError('Retain every current original page counterpart input')
    for entity, minimal, count, optimization, geometry, missing, after in itertools.product(
            ['person', 'product', 'order', 'line'], [False, True],
            ['none', 'count', 'named', 'aggregate'], ['none', 'continuous', 'id_set'],
            [(0, 0), (0, 1), (1, 1), (2, 2), (2**64 - 1, 2)], [False, True], [False, True]):
        offset, size = geometry
        cases.append(dict(id=f'current_page_{len(cases) - 1408:04d}', family='page_current',
            input=dict(entity=entity, minimal=minimal, count=count,
                optimization=optimization, max_ids=100, filters=['{}'], return_type='native',
                missing_table=missing, offset=offset, limit=size, mode='page',
                after_purpose=after, rounds=2,
                pagination=[dict(op='page_number', number=3, size=4)])))
    if len(cases) != 3328 or len({row['id'] for row in cases}) != len(cases):
        raise ValueError('Require all 1,408 + 1,920 unique ordered inputs')
    return dict(schema='teaql.cpp.page_convenience_cases.v1',
        current_request_corpus_sha256=hashlib.sha256(
            (ROOT / 'tests/parity/request_execution_corpus_8_2_0.json').read_bytes()).hexdigest(),
        historical_inputs_sha256=current['historical_inputs_sha256'],
        counterpart='preserve requested count or count(); page_offset(offset, limit); execute_for_list(context)',
        cases=cases)


def main():
    raw = (json.dumps(make_corpus(), ensure_ascii=False, indent=2) + '\n').encode()
    if OUTPUT.exists() and OUTPUT.read_bytes() != raw:
        raise ValueError('Preserve published page inputs')
    OUTPUT.write_bytes(raw)
    print(json.dumps(dict(cases=3328, bytes=len(raw), sha256=hashlib.sha256(raw).hexdigest())))


if __name__ == '__main__':
    main()
