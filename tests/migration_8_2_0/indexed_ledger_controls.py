"""Corruption rejection remains active in imported, ordinary and optimized gates."""
import copy
import tempfile
from pathlib import Path
import indexed_ledger_contract as gate
import indexed_ledger_inputs as c


def rejected(action):
    try:
        action()
    except (ValueError, KeyError, TypeError, OSError):
        return
    raise RuntimeError('A corrupted input was accepted')


def main():
    expected = gate.original()
    corpus = c.corpus()
    mutations = [[], corpus[:-1], list(reversed(corpus))]
    changed = copy.deepcopy(corpus)
    changed[0]['actions'][0]['field'] = 'altered'
    mutations.append(changed)
    changed = copy.deepcopy(corpus)
    changed[1]['id'] = True
    mutations.append(changed)
    for changed in mutations:
        rejected(lambda: c.validate_corpus(changed))
    rejected(lambda: c.strict_json('{"id":0,"id":1}'))
    rejected(lambda: c.strict_json('{"id":NaN}'))
    for kind in ['missing', 'extra', 'identity', 'step', 'diagnostic', 'owner', 'lifecycle', 'registry', 'error']:
        changed = copy.deepcopy(expected)
        if kind == 'missing': changed.pop()
        elif kind == 'extra': changed.append(copy.deepcopy(changed[-1]))
        elif kind == 'identity': changed[0]['id'] = True
        elif kind == 'step': changed[0]['steps'].pop()
        elif kind == 'diagnostic': changed[0]['steps'][0]['states'][0]['pretty'] = 'altered'
        elif kind == 'owner': changed[0]['steps'][0]['states'][0]['owners'] = []
        elif kind == 'lifecycle': changed[0]['steps'][0]['states'][0]['new'] = ['altered']
        elif kind == 'registry': changed[-1]['steps'][-1]['registry']['indexed'][0] = {'name':'altered'}
        else:
            step = next(step for row in changed for step in row['steps']
                        if isinstance(step['result'], dict) and 'panic' in step['result'])
            step['result'] = None
        rejected(lambda: gate.compare(changed, expected))
    with tempfile.TemporaryDirectory(prefix='teaql_indexed_ledger_controls_') as temporary:
        destination = Path(temporary)
        for name in ['report.json', 'observations.json.gz']:
            for item in gate.ORIGINAL.iterdir():
                if item.is_file():
                    (destination / item.name).write_bytes(item.read_bytes())
            data = (destination / name).read_bytes()
            (destination / name).write_bytes(data[:-1] + bytes([data[-1] ^ 1]))
            rejected(lambda: gate.original(destination))
    print('7 malformed corpora/JSON, 9 observation corruptions and 2 receipts rejected')


if __name__ == '__main__':
    main()
