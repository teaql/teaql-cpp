"""Literal common descriptor operations; alias/lifetime controls remain C++ specific."""
from pathlib import Path
import hashlib
import json

ROOT = Path(__file__).resolve().parents[2]
REFERENCE = ROOT / '.reference/teaql_rs_8_2_0'
COMMIT = 'ebbc6c3ef3f241e4f35f4db997944fe31853cc51'
CORPUS = ROOT / 'tests/parity/shared_descriptors_corpus_8_2_0.json'


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def strict_json(text):
    def object_pairs(pairs):
        value = {}
        for key, item in pairs:
            require(key not in value, 'Duplicate JSON key')
            value[key] = item
        return value
    def invalid(value):
        raise ValueError('Non-finite JSON: ' + value)
    return json.loads(text, object_pairs_hook=object_pairs, parse_constant=invalid)


def corpus():
    rows = []
    def add(actions):
        rows.append({'id': len(rows), 'actions': actions})
    edits = []
    for text in ['', 'short', 'A deliberately long physical or service identifier', 'Café 学校']:
        for op in ['table', 'service']:
            edits.append({'op':op,'value':text})
    for value in [None, 0, 127]:
        edits.append({'op':'max','value':value})
    for names in [[], ['secret'], ['secret','secret','name']]:
        edits.append({'op':'mask','value':names})
    for kind in ['I64','U64','Text','Decimal']:
        for int32 in [False, True]:
            edits.append({'op':'property','name':'count','kind':kind,'int32':int32})
    for kind in ['Text','I64']:
        edits.append({'op':'context_property','name':'owner','kind':kind,'value':'  School  '})
    for many in [False,True]:
        edits.append({'op':'relation','many':many})
    edits += [{'op':'child'}, *[{'op':'symbols','value':name} for name in ['a','b','bad','invalid']]]
    for target in [0,1]:
        for edit in edits:
            add([{'op':'clone','source':0,'target':1}, {**edit,'target':target},
                 {'op':'clone','source':target,'target':2}, {'op':'storage','source':target,'target':2}])
    for name in ['Academy','TrainingAcademy','', '学校']:
        add([{'op':'new','target':1,'value':name}, {'op':'inherit','target':1,'source':0},
             {'op':'child','target':1}, {'op':'clone','source':1,'target':2},
             {'op':'table','target':1,'value':'custom_child'},
             {'op':'storage','source':2,'target':2}, {'op':'drop','target':0}])
    add([{'op':'clone','source':0,'target':1},{'op':'inherit','source':0,'target':0},
         {'op':'new','target':2,'value':'Academy'},
         {'op':'inherit','source':0,'target':2}, {'op':'storage','source':0,'target':2}])
    return rows


def validate_corpus(value):
    require(json.dumps(value, sort_keys=True, allow_nan=False) ==
            json.dumps(corpus(), sort_keys=True, allow_nan=False), 'Literal descriptor corpus differs')
    return value


if __name__ == '__main__':
    CORPUS.write_text(json.dumps(corpus(), indent=2, ensure_ascii=False) + '\n')
