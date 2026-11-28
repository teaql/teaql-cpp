"""Imported descriptor gate corruption controls, including optimized Python."""
import copy
from pathlib import Path
import tempfile
import shared_descriptors_contract as gate
import shared_descriptors_inputs as c


def reject(action):
    try:
        action()
    except (ValueError, KeyError, TypeError, OSError):
        return
    raise RuntimeError('A corrupted descriptor input was accepted')


def main():
    expected = gate.original()
    cases = c.corpus()
    invalid = [[], cases[:-1], list(reversed(cases))]
    changed = copy.deepcopy(cases)
    changed[1]['id'] = True
    invalid.append(changed)
    changed = copy.deepcopy(cases)
    changed[0]['actions'][0]['source'] = 2
    invalid.append(changed)
    for value in invalid:
        reject(lambda: c.validate_corpus(value))
    reject(lambda: c.strict_json('{"id":0,"id":1}'))
    reject(lambda: c.strict_json('{"id":NaN}'))
    for kind in ['missing','extra','id','step','diagnostic','root','lookup','names','shared','root_shared','matrix_type','error']:
        changed = copy.deepcopy(expected)
        state = changed[0]['before']
        if kind == 'missing':
            changed.pop()
        elif kind == 'extra':
            changed.append(copy.deepcopy(changed[-1]))
        elif kind == 'id':
            changed[0]['id'] = False
        elif kind == 'step':
            changed[0]['steps'].pop()
        elif kind == 'diagnostic':
            state['states'][0]['pretty'] = 'altered'
        elif kind == 'root':
            state['states'][0]['root'] = 'altered'
        elif kind == 'lookup':
            state['states'][0]['name_lookup'] = None
        elif kind == 'names':
            state['states'][0]['writable'] = []
        elif kind == 'shared':
            state['shared'][0][0] = False
        elif kind == 'root_shared':
            state['roots'][0][0] = False
        elif kind == 'matrix_type':
            state['shared'][0][0] = 1
        else:
            step = next(step for row in changed for step in row['steps'] if step['result'] is not None)
            step['result'] = None
        reject(lambda: gate.compare(changed, expected))
    with tempfile.TemporaryDirectory(prefix='teaql_shared_descriptors_controls_') as temporary:
        destination = Path(temporary)
        for name in ['report.json','observations.json.gz','src_main.rs.gz','unchanged_tests.log']:
            for path in gate.ORIGINAL.iterdir():
                if path.is_file():
                    (destination / path.name).write_bytes(path.read_bytes())
            path = destination / name
            data = path.read_bytes()
            path.write_bytes(data[:-1] + bytes([data[-1] ^ 1]))
            reject(lambda: gate.original(destination))
    print('7 malformed corpus/JSON controls, 12 observation corruptions and 4 receipts rejected')


if __name__ == '__main__':
    main()
