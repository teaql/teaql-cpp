#!/usr/bin/env python3
"""Catalog immutable evidence snapshots and restore their exact combined files."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import tempfile

import evidence_archive as archive

SCHEMA = 'teaql.evidence_catalog.v1'
ROOT = Path(__file__).resolve().parents[1]


def regular_path(base, name):
    archive.valid_path(name)
    path = base
    for part in Path(name).parts:
        path = path / part
        archive.require(not path.is_symlink(), 'Symbolic catalog paths are unsupported')
    return path


def snapshot_files(parent, snapshots):
    archive.require(type(snapshots) is list and bool(snapshots), 'Require explicit immutable snapshots')
    seen, manifests, latest = set(), [], {}
    for index, row in enumerate(snapshots):
        archive.members(row, ['path', 'manifest_sha256'])
        archive.valid_digest(row['manifest_sha256'])
        path = regular_path(parent, row['path'])
        archive.require(row['path'] not in seen, 'Duplicate snapshot path')
        seen.add(row['path'])
        archive.require(archive.file_digest(path / 'manifest.json') == row['manifest_sha256'],
                        'A catalog snapshot manifest changed')
        manifest = archive.load_manifest(path)
        manifests.append((path, manifest))
        for item in manifest['files']:
            latest[item['path']] = {'path': item['path'], 'bytes': item['bytes'],
                                    'sha256': item['sha256'], 'snapshot': index}
    for name in latest:
        archive.require(not any(str(p) in latest for p in Path(name).parents if str(p) != '.'),
                        'A combined file cannot also be a parent directory')
    files = [latest[name] for name in sorted(latest, key=lambda name: name.encode('utf-8'))]
    return manifests, files


def load(catalog):
    catalog = Path(catalog).absolute()
    archive.require(catalog.is_file() and not catalog.is_symlink(), 'Use a regular catalog file')
    value = archive.strict_json(catalog.read_bytes())
    archive.members(value, ['schema', 'logical_prefix', 'snapshots', 'files'])
    archive.require(value['schema'] == SCHEMA, 'Unsupported evidence catalog schema')
    archive.valid_path(value['logical_prefix'])
    manifests, expected = snapshot_files(catalog.parent, value['snapshots'])
    archive.require(type(value['files']) is list, 'Require the complete combined file inventory')
    for row in value['files']:
        archive.members(row, ['path', 'bytes', 'sha256', 'snapshot'])
        archive.valid_path(row['path'])
        archive.valid_digest(row['sha256'])
        archive.require(type(row['bytes']) is int and row['bytes'] >= 0
                        and type(row['snapshot']) is int, 'Invalid catalog size or snapshot identity')
    archive.require(value['files'] == expected, 'The catalog must select every latest file exactly once')
    return value, manifests


def create(snapshots, logical_prefix, output):
    output = archive.new_output(output)
    archive.valid_path(logical_prefix)
    rows = []
    for path in snapshots:
        path = Path(path).absolute()
        archive.require(path.is_relative_to(output.parent), 'Keep snapshots below the catalog directory')
        name = str(path.relative_to(output.parent))
        regular_path(output.parent, name)
        rows.append({'path': name, 'manifest_sha256': archive.file_digest(path / 'manifest.json')})
    _, files = snapshot_files(output.parent, rows)
    value = {'schema': SCHEMA, 'logical_prefix': logical_prefix, 'snapshots': rows, 'files': files}
    with tempfile.TemporaryDirectory(prefix='.teaql_catalog_create_', dir=output.parent) as temporary:
        staged = Path(temporary) / 'catalog.json'
        staged.write_text(json.dumps(value, indent=2, ensure_ascii=True) + '\n')
        archive.require(not output.exists() and not output.is_symlink(), 'Preserve an existing catalog')
        # A hard link publishes the complete file and refuses an existing destination.
        os.link(staged, output)
    return value


def verify(catalog):
    value, manifests = load(catalog)
    for path, _ in manifests:
        archive.verify(path)
    return value


def validate_destination(output, manifests):
    paths = {path.resolve() for path, _ in manifests}
    archive.require(not any(output == path or output.is_relative_to(path)
                            or path.is_relative_to(output) for path in paths),
                    'A restoration cannot overlap its source snapshots')


def restore(catalog, output):
    value, manifests = load(catalog)
    output = archive.new_output(output)
    validate_destination(output, manifests)
    indexed = [{row['path']: row for row in manifest['files']} for _, manifest in manifests]
    with tempfile.TemporaryDirectory(prefix='.teaql_catalog_restore_', dir=output.parent) as temporary:
        owned = Path(temporary) / 'evidence'
        owned.mkdir()
        for row in value['files']:
            path, manifest = manifests[row['snapshot']]
            original = indexed[row['snapshot']][row['path']]
            destination = owned / row['path']
            destination.parent.mkdir(parents=True, exist_ok=True)
            checksum = hashlib.sha256()
            with destination.open('xb') as stream:
                for chunk in original['chunks']:
                    raw = archive.object_bytes(path, chunk['sha256'], manifest['objects'][chunk['sha256']])
                    stream.write(raw)
                    checksum.update(raw)
            archive.require(destination.stat().st_size == row['bytes']
                            and checksum.hexdigest() == row['sha256'], 'Restored catalog file differs')
        archive.require(not output.exists() and not output.is_symlink(), 'Preserve an existing evidence tree')
        owned.rename(output)
    return value


def prepare(catalog, root):
    value, manifests = load(catalog)
    root = Path(root)
    archive.require(root.is_dir() and not root.is_symlink(), 'Use an existing regular repository root')
    root = root.resolve()
    destination = regular_path(root, value['logical_prefix'])
    validate_destination(destination, manifests)
    if not destination.exists():
        destination.parent.mkdir(parents=True, exist_ok=True)
        return restore(catalog, destination)
    archive.require(destination.is_dir(), 'Preserve a conflicting evidence destination')
    for row in value['files']:
        path = regular_path(destination, row['path'])
        archive.require(path.is_file() and path.stat().st_size == row['bytes']
                        and archive.file_digest(path) == row['sha256'],
                        'Existing evidence is incomplete or differs; preserve it: ' + row['path'])
    return value


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    commands = parser.add_subparsers(dest='command', required=True)
    make = commands.add_parser('create')
    make.add_argument('--snapshot', type=Path, action='append', required=True)
    make.add_argument('--logical-prefix', required=True)
    make.add_argument('--output', type=Path, required=True)
    for name in ['verify', 'restore', 'prepare']:
        action = commands.add_parser(name)
        action.add_argument('--catalog', type=Path, required=True)
        if name == 'restore':
            action.add_argument('--output', type=Path, required=True)
        elif name == 'prepare':
            action.add_argument('--root', type=Path, default=ROOT)
    args = parser.parse_args()
    if args.command == 'create':
        value = create(args.snapshot, args.logical_prefix, args.output)
    elif args.command == 'verify':
        value = verify(args.catalog)
    elif args.command == 'restore':
        value = restore(args.catalog, args.output)
    else:
        value = prepare(args.catalog, args.root)
    print(json.dumps({'command': args.command, 'files': len(value['files']),
                      'raw_bytes': sum(row['bytes'] for row in value['files']),
                      'snapshots': len(value['snapshots']),
                      'latest_payloads_verified': args.command != 'create',
                      'all_snapshot_payloads_verified': args.command == 'verify'}))


if __name__ == '__main__':
    main()
