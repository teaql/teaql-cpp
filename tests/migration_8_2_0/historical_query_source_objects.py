"""Read complete SHA-256 identities from immutable original Git source objects."""
import hashlib
from pathlib import Path
import re
import subprocess

from historical_query_inputs import ROOT, require

CPP = '77652acb641c07a42546b4d90240b38bafd92e61'
RUST = 'fe82a18982415f1746df9a2cf7c42f5e9abdc6d3'


def names_checked(names):
    require(type(names) is list and names and all(type(name) is str and name
        and Path(name).parts and not Path(name).is_absolute() and str(Path(name)) == name
        and '..' not in Path(name).parts and '\n' not in name and '\0' not in name
        for name in names) and len(set(names)) == len(names),
        'Original source-object names must be unique canonical relative paths')
    return names


def parse_tree(contents, names):
    names_checked(names)
    require(type(contents) is bytes, 'A raw original Git source tree is required')
    wanted, found = set(names), {}
    for entry in contents.split(b'\0'):
        if not entry:
            continue
        header, name = entry.split(b'\t', 1)
        mode, kind, identity = header.split()
        relative = name.decode()
        if relative not in wanted:
            continue
        require(relative not in found and mode in [b'100644', b'100755'] and kind == b'blob'
                and re.fullmatch(b'[0-9a-f]{40}', identity) is not None,
                'An original source must be one regular Git blob: ' + relative)
        found[relative] = identity.decode()
    require(set(found) == wanted, 'The complete requested original source tree is required')
    return found


def parse_batch(contents, names, objects):
    names_checked(names)
    require(type(contents) is bytes and type(objects) is dict and set(objects) == set(names)
            and all(type(value) is str and re.fullmatch('[0-9a-f]{40}', value) for value in objects.values()),
            'An exact original source-object request is required')
    position, result = 0, {}
    for name in names:
        end = contents.find(b'\n', position)
        require(end >= position, 'An original Git object header is missing')
        parts = contents[position:end].split()
        require(len(parts) == 3 and parts[0].decode() == objects[name] and parts[1] == b'blob'
                and re.fullmatch(b'[0-9]+', parts[2]) is not None,
                'The original Git object identity or kind differs: ' + name)
        count = int(parts[2])
        position = end + 1
        require(count <= len(contents) - position - 1, 'An original Git object is truncated')
        body = contents[position:position + count]
        position += count
        require(contents[position:position + 1] == b'\n', 'An original Git object boundary differs')
        position += 1
        identity = hashlib.sha1(b'blob ' + str(count).encode() + b'\0' + body).hexdigest()
        require(identity == objects[name], 'The original Git object bytes differ: ' + name)
        result[name] = hashlib.sha256(body).hexdigest()
    require(position == len(contents), 'Unexpected trailing original Git objects')
    return result


def hashes(names, reference='cpp'):
    names_checked(names)
    require(reference in ['cpp', 'rust'], 'Use an explicit retained original source reference')
    repository, commit = (ROOT, CPP) if reference == 'cpp' else (ROOT / '.reference/teaql-rs', RUST)
    tree = subprocess.check_output(['git', '-C', str(repository), 'ls-tree', '-r', '-z', commit])
    objects = parse_tree(tree, names)
    request = ''.join(objects[name] + '\n' for name in names).encode()
    contents = subprocess.check_output(['git', '-C', str(repository), 'cat-file', '--batch'], input=request)
    return parse_batch(contents, names, objects)
