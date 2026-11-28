"""Exercise complete-family inventory admission through direct and imported helpers."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import historical_query_family as gate


def main():
    value = gate.validate(gate.strict_json(gate.OUTPUT.read_text()))
    spec = importlib.util.spec_from_file_location('imported_query_family', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    imported.canonical = gate.canonical
    corruptions = []
    for key in value:
        changed = copy.deepcopy(value)
        changed[key] = None
        corruptions.append(changed)
    for key, replacement in [('role', 'all_inputs_qualified'), ('cases', True),
                              ('observer_owners', []), ('sha256', 'wrong')]:
        changed = copy.deepcopy(value)
        changed['corpora'][0][key] = replacement
        corruptions.append(changed)
    for key in ['targets', 'tests', 'fixture_closure']:
        changed = copy.deepcopy(value)
        changed['profiles'][0][key] = changed['profiles'][0][key][:-1]
        corruptions.append(changed)
    changed = copy.deepcopy(value)
    changed['corpora'].append(copy.deepcopy(changed['corpora'][0]))
    corruptions.append(changed)
    changed = copy.deepcopy(value)
    changed['complete_registry_families'][0]['contracts'].pop()
    corruptions.append(changed)
    count = 0
    for module in [gate, imported]:
        module.validate(copy.deepcopy(value))
        for changed in corruptions:
            try:
                module.validate(changed)
            except ValueError:
                count += 1
            else:
                raise ValueError('An incomplete or relabeled original family was admitted')
    for text in ['{"id":1,"id":2}', 'NaN', 'Infinity', '1e9999']:
        try:
            gate.strict_json(text)
        except ValueError:
            count += 1
        else:
            raise ValueError('Invalid family harness JSON was admitted')
    print(json.dumps({'valid_corpora': len(value['corpora']),
                      'imported_corruptions_rejected': count, 'optimized': bool(sys.flags.optimize)}))


if __name__ == '__main__':
    main()
