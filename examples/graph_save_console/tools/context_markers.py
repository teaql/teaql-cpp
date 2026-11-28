"""Check or restore only the declared generated C++ implementation marker."""
import argparse
import json
from pathlib import Path


def require(condition, message):
    if not condition:
        raise ValueError(message)


def unique(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, 'Duplicate marker manifest key')
        result[key] = value
    return result


def synchronize(root, *, check):
    root = Path(root).resolve()
    manifest = json.loads((root / 'context-markers.json').read_text(), object_pairs_hook=unique)
    require(type(manifest) is dict and set(manifest) == {'schema', 'markers'}
            and manifest['schema'] == 'teaql.cpp.workspace_markers.v1', 'Unknown C++ workspace marker schema')
    require(type(manifest['markers']) is list and len(manifest['markers']) == 1, 'One generated boundary required')
    marker = manifest['markers'][0]
    require(type(marker) is dict and set(marker) == {'directory', 'marker', 'guidance', 'content'},
            'Complete marker fields required')
    require(marker['directory'] == 'cpp_lib_core/lib' and marker['marker'] == '.agent-no-read.md'
            and marker['guidance'] == 'cpp_lib_core/docs/generated_library_guidance.md'
            and type(marker['content']) is str and marker['content'].startswith('# Generated implementation\n'),
            'Only the generated library implementation may be marked')
    target = root / marker['directory'] / marker['marker']
    require(all(not path.is_symlink() for path in [root / 'cpp_lib_core', target.parent, target]),
            'Marker paths cannot use symbolic aliases')
    require(target.parent.is_dir() and (root / marker['guidance']).is_file(),
            'The generated implementation and readable guidance must exist')
    expected = marker['content'].encode('utf-8')
    if check:
        require(target.is_file() and target.read_bytes() == expected, 'Restore the generated implementation marker')
    elif not target.is_file() or target.read_bytes() != expected:
        target.write_bytes(expected)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_mutually_exclusive_group(required=True)
    actions.add_argument('--check', action='store_true')
    actions.add_argument('--restore', action='store_true')
    args = parser.parse_args()
    synchronize(Path(__file__).resolve().parents[1], check=args.check)
    print('Generated implementation marker is current')


if __name__ == '__main__':
    main()
