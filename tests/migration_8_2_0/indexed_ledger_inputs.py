"""Literal, shared public-API sequences for generated ledger ownership."""
from pathlib import Path
import hashlib
import json

ROOT = Path(__file__).resolve().parents[2]
REFERENCE = ROOT / '.reference/teaql_rs_8_2_0'
COMMIT = 'ebbc6c3ef3f241e4f35f4db997944fe31853cc51'
CORPUS = ROOT / 'tests/parity/indexed_ledger_corpus_8_2_0.json'


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def strict_json(text):
    def pairs(items):
        output = {}
        for key, value in items:
            require(key not in output, 'Duplicate JSON key')
            output[key] = value
        return output
    return json.loads(text, object_pairs_hook=pairs,
                      parse_constant=lambda value: (_ for _ in ()).throw(ValueError(value)))


def corpus():
    rows = []
    def add(kind, actions):
        rows.append({'id': len(rows), 'kind': kind, 'actions': actions})
    def op(action, state=0, key='a', identity=7, **more):
        return {'op': action, 'state': state, 'key': key, 'id': identity, **more}
    for key in ['named', 'a', 'b', 'c', 'peer']:
        for owner in ['a', 'b', 'c', 'peer', 'invalid']:
            for slot in [0, 3, 4294967295]:
                add('ledger', [op('set', key=key, field='#extra', value=None),
                    op('slot', key=key, owner=owner, slot=slot, value=12),
                    op('get_slot', key=key, owner=owner, slot=slot)])
    for left in ['named', 'a', 'b', 'c']:
        for right in ['named', 'a', 'b', 'c']:
            for lifecycle in ['slot', 'new', 'delete', 'recover']:
                add('ledger', [op('set', key='named', field='#extra', value='caller'),
                    op('slot', key=left, owner='a' if left == 'named' else left, slot=3, value=11),
                    op(lifecycle, state=1, key=right, owner='b' if right == 'named' else right,
                       slot=3, value=22),
                    op('compose'), op('get_slot', owner='a', slot=3)])
    for key in ['named', 'a', 'b', 'c']:
        add('ledger', [op('slot', key=key, owner='a' if key == 'named' else key, slot=3, value=10),
            op('push'), op('slot', key=key, owner='a' if key == 'named' else key, slot=3, value=None),
            op('get_slot', owner='a' if key == 'named' else key, slot=3), op('pop'),
            op('get_slot', owner='a' if key == 'named' else key, slot=3),
            op('clear'), op('get_slot', owner='a', slot=3), op('commit')])
    for first in [None, 'a', 'b', 'c']:
        for second in [None, 'a', 'b', 'c', 'bad', 'invalid']:
            add('registry', [{'op':'register', 'name':'Item', 'owner':first, 'checked':True, 'table':'first'},
                {'op':'register', 'name':'Item', 'owner':second, 'checked':True, 'table':'second'},
                {'op':'clone'}, {'op':'unbind'}, {'op':'clone'}])
    for alias in ['Alias', 'Item', 'Peer']:
        add('registry', [{'op':'register', 'name':'Item', 'owner':'a', 'checked':False, 'table':'first'},
            {'op':'register', 'name':alias, 'owner':'a', 'checked':False, 'table':'alias'},
            {'op':'clone'}, {'op':'unbind'}, {'op':'clone'}])
    for name in ['Item', 'Peer']:
        for owner in ['bad', 'invalid', 'peer']:
            add('registry', [{'op':'register', 'name':name, 'owner':owner, 'checked':True, 'table':'invalid'},
                {'op':'clone'}])
    return rows


def validate_corpus(value):
    require(json.dumps(value, sort_keys=True, allow_nan=False) ==
            json.dumps(corpus(), sort_keys=True, allow_nan=False), 'The literal ledger corpus differs')
    return value


if __name__ == '__main__':
    CORPUS.write_text(json.dumps(corpus(), indent=2) + '\n')
