"""Reject corrupted original source trees, object streams and reference choices."""
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import sys

from historical_query_inputs import ROOT, require
import historical_query_source_objects as gate


def rejected(callback):
    try:
        callback()
    except (ValueError, TypeError, KeyError, OSError, UnicodeError):
        return
    raise ValueError('Corrupt original source-object evidence was admitted')


def main():
    names = ['CMakeLists.txt', 'upstream.lock.json']
    tree = subprocess.check_output(['git', '-C', str(ROOT), 'ls-tree', '-r', '-z', gate.CPP])
    objects = gate.parse_tree(tree, names)
    raw = subprocess.check_output(['git', '-C', str(ROOT), 'cat-file', '--batch'],
        input=''.join(objects[name] + '\n' for name in names).encode())
    direct = {name: hashlib.sha256(subprocess.check_output(
        ['git', '-C', str(ROOT), 'show', gate.CPP + ':' + name])).hexdigest() for name in names}
    spec = importlib.util.spec_from_file_location('imported_original_source_objects', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    corruptions = [raw[:-1], raw + b'junk', b'', raw.replace(b' blob ', b' tree ', 1),
                   raw.replace(objects[names[0]].encode(), b'0' * 40, 1)]
    first_end = raw.index(b'\n')
    corruptions.append(raw[:first_end] + b'\nX' + raw[first_end + 2:])
    header = raw[:first_end].split()
    corruptions.append(b' '.join(header[:2] + [b'99999999999999999999999999']) + raw[first_end:])
    corruptions.append(b' '.join(header[:2] + [b'-1']) + raw[first_end:])
    first_size = int(header[2])
    first_record_end = first_end + 1 + first_size + 1
    corruptions.append(raw[first_record_end:] + raw[:first_record_end])
    corruptions.append(raw[:first_record_end] + raw[:first_record_end])
    controls = 0
    for module in [gate, imported]:
        require(module.hashes(names) == module.parse_batch(raw, names, objects) == direct,
                'The actual original batch differs from independent Git source reads')
        rust = module.hashes(['Cargo.lock'], 'rust')
        require(rust == {'Cargo.lock': hashlib.sha256(subprocess.check_output(
            ['git', '-C', str(ROOT / '.reference/teaql-rs'), 'show', gate.RUST + ':Cargo.lock'])).hexdigest()},
            'The retained Rust reference differs')
        for corrupt in corruptions:
            rejected(lambda: module.parse_batch(corrupt, names, objects))
            controls += 1
        for invalid in [[], [names[0], names[0]], ['.'], ['/absolute'], ['../escape'], ['a/../b'],
                        ['a//b'], ['a\nb'], ['a\0b'], [True], 'CMakeLists.txt']:
            rejected(lambda: module.names_checked(invalid))
            controls += 1
        for changed in [tree.replace(b'100644 blob ' + objects[names[0]].encode(),
                                    b'120000 blob ' + objects[names[0]].encode(), 1),
                        tree + next(entry for entry in tree.split(b'\0')
                                    if entry.endswith(b'\tCMakeLists.txt')) + b'\0', b'']:
            rejected(lambda: module.parse_tree(changed, names))
            controls += 1
        rejected(lambda: module.hashes(names, 'active_branch'))
        controls += 1
    require(controls == 50, 'Preserve the complete direct/imported source-object controls')
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'direct_and_imported': True,
        'corruptions_rejected': controls, 'original_cpp_and_rust_objects_verified': True,
        'runtime_executed': False}))


if __name__ == '__main__':
    main()
