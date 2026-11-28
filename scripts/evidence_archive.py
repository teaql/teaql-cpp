#!/usr/bin/env python3
"""Pack, verify and restore byte-exact evidence without rewriting its payloads."""
import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import tempfile

SCHEMA = 'teaql.evidence_archive.v1'
MAX_CHUNK = 32 * 1024 * 1024


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def file_digest(path):
    result = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            result.update(block)
    return result.hexdigest()


def strict_json(data):
    def unique(pairs):
        result = {}
        for key, value in pairs:
            require(key not in result, 'Duplicate JSON key: ' + key)
            result[key] = value
        return result

    def invalid(value):
        raise ValueError('Non-finite JSON number: ' + value)

    return json.loads(data, object_pairs_hook=unique, parse_constant=invalid)


def valid_path(name):
    require(type(name) is str and bool(name) and '\\' not in name and '\0' not in name
            and ':' not in name and not name.startswith('/'), 'Require a relative POSIX file identity')
    parts = name.split('/')
    require(all(part not in ['', '.', '..'] for part in parts)
            and str(PurePosixPath(name)) == name, 'Reject ambiguous or traversing file identities')
    return name


def valid_digest(value):
    require(type(value) is str and re.fullmatch('[0-9a-f]{64}', value) is not None,
            'Require a lowercase SHA-256 digest')


def members(value, keys):
    require(type(value) is dict and set(value) == set(keys), 'Unexpected manifest members')


def validate_manifest(value):
    members(value, ['schema', 'chunk_bytes', 'excluded_paths', 'files', 'objects'])
    require(value['schema'] == SCHEMA and type(value['chunk_bytes']) is int
            and 1 <= value['chunk_bytes'] <= MAX_CHUNK, 'Unsupported archive schema/chunk bound')
    require(type(value['excluded_paths']) is list
            and all(type(p) is str for p in value['excluded_paths']), 'Require explicit exclusions')
    require(len(set(value['excluded_paths'])) == len(value['excluded_paths']), 'Duplicate exclusion')
    for name in value['excluded_paths']:
        valid_path(name)
    require(type(value['files']) is list and type(value['objects']) is dict, 'Require full file/object tables')
    paths, referenced = set(), set()
    for row in value['files']:
        members(row, ['path', 'bytes', 'sha256', 'chunks'])
        name = valid_path(row['path'])
        require(name not in paths and name not in value['excluded_paths'], 'Duplicate or excluded file')
        paths.add(name)
        require(type(row['bytes']) is int and row['bytes'] >= 0
                and type(row['chunks']) is list, 'Invalid file size/chunks')
        valid_digest(row['sha256'])
        total = 0
        for chunk in row['chunks']:
            members(chunk, ['sha256', 'bytes'])
            valid_digest(chunk['sha256'])
            require(type(chunk['bytes']) is int and 0 < chunk['bytes'] <= value['chunk_bytes'],
                    'Invalid raw chunk size')
            total += chunk['bytes']
            referenced.add(chunk['sha256'])
        require(total == row['bytes'] and bool(row['chunks']) == bool(row['bytes']),
                'Incomplete file chunk sequence')
    for name in paths:
        require(not any(str(parent) in paths for parent in PurePosixPath(name).parents
                        if str(parent) != '.'), 'A file cannot also be a parent directory')
    require(set(value['objects']) == referenced, 'Missing or extra object identities')
    for key, row in value['objects'].items():
        valid_digest(key)
        members(row, ['raw_bytes', 'compressed_bytes', 'compressed_sha256'])
        valid_digest(row['compressed_sha256'])
        require(type(row['raw_bytes']) is int and 0 < row['raw_bytes'] <= value['chunk_bytes']
                and type(row['compressed_bytes']) is int
                and 0 < row['compressed_bytes'] <= MAX_CHUNK + 65536, 'Invalid object size')
    for row in value['files']:
        for chunk in row['chunks']:
            require(value['objects'][chunk['sha256']]['raw_bytes'] == chunk['bytes'],
                    'Chunk/object size mismatch')
    return value


def load_manifest(archive):
    require(archive.is_dir() and not archive.is_symlink(), 'Use a regular archive directory')
    require({p.name for p in archive.iterdir()} == {'manifest.json', 'objects'},
            'Unexpected archive root members')
    require(not any(p.is_symlink() for p in archive.rglob('*')), 'Symbolic archive aliases are unsupported')
    manifest = validate_manifest(strict_json((archive / 'manifest.json').read_bytes()))
    objects = archive / 'objects'
    require(objects.is_dir() and {p.name for p in objects.iterdir()}
            == {key + '.gz' for key in manifest['objects']}, 'Missing or extra object files')
    require(all(p.is_file() for p in objects.iterdir()), 'Object entries must be regular files')
    return manifest


def object_bytes(archive, key, record):
    path = archive / 'objects' / (key + '.gz')
    require(path.stat().st_size == record['compressed_bytes']
            and file_digest(path) == record['compressed_sha256'], 'Compressed object identity mismatch')
    with gzip.open(path, 'rb') as stream:
        raw = stream.read(record['raw_bytes'] + 1)
    require(len(raw) == record['raw_bytes'] and digest(raw) == key, 'Raw object identity mismatch')
    return raw


def verify(archive, destination=None):
    archive = Path(archive).absolute()
    manifest = load_manifest(archive)
    for row in manifest['files']:
        result = hashlib.sha256()
        output = None
        try:
            if destination is not None:
                path = destination / row['path']
                path.parent.mkdir(parents=True, exist_ok=True)
                output = path.open('xb')
            for chunk in row['chunks']:
                raw = object_bytes(archive, chunk['sha256'], manifest['objects'][chunk['sha256']])
                result.update(raw)
                if output is not None:
                    output.write(raw)
            require(result.hexdigest() == row['sha256'], 'Reconstructed file identity mismatch: ' + row['path'])
        finally:
            if output is not None:
                output.close()
    return manifest


def new_output(output):
    output = Path(output).absolute()
    require(not output.exists() and not output.is_symlink() and output.parent.is_dir(),
            'Preserve existing outputs and require an existing parent directory')
    return output.parent.resolve() / output.name


def pack(source, output, excluded=(), chunk_bytes=MAX_CHUNK):
    source = Path(source).absolute()
    require(source.is_dir() and not source.is_symlink(), 'Use a regular source directory')
    source, output = source.resolve(), new_output(output)
    require(not output.is_relative_to(source),
            'Use a source directory and a new output outside it')
    require(type(chunk_bytes) is int and 1 <= chunk_bytes <= MAX_CHUNK, 'Invalid requested chunk bound')
    excluded = [valid_path(name) for name in excluded]
    require(len(excluded) == len(set(excluded)), 'Duplicate source exclusion')
    excluded = set(excluded)
    paths = sorted(source.rglob('*'), key=lambda p: str(p.relative_to(source)).encode('utf-8'))
    require(not any(p.is_symlink() for p in paths), 'Symbolic source aliases are unsupported')
    require(all(p.is_file() or p.is_dir() for p in paths), 'Unsupported special source entry')
    manifest = dict(schema=SCHEMA, chunk_bytes=chunk_bytes, excluded_paths=sorted(excluded), files=[], objects={})
    with tempfile.TemporaryDirectory(prefix='.teaql_evidence_pack_', dir=output.parent) as temporary:
        owned = Path(temporary) / 'archive'
        objects = owned / 'objects'
        objects.mkdir(parents=True)
        for path in paths:
            if not path.is_file() or str(path.relative_to(source)) in excluded:
                continue
            name = valid_path(str(path.relative_to(source)))
            before = path.stat()
            row = dict(path=name, bytes=0, sha256='', chunks=[])
            result = hashlib.sha256()
            with path.open('rb') as stream:
                for raw in iter(lambda: stream.read(chunk_bytes), b''):
                    key = digest(raw)
                    result.update(raw)
                    row['bytes'] += len(raw)
                    row['chunks'].append(dict(sha256=key, bytes=len(raw)))
                    if key not in manifest['objects']:
                        target = objects / (key + '.gz')
                        with target.open('xb') as compressed:
                            with gzip.GzipFile(filename='', fileobj=compressed, mode='wb',
                                               compresslevel=6, mtime=0) as writer:
                                writer.write(raw)
                        manifest['objects'][key] = dict(raw_bytes=len(raw), compressed_bytes=target.stat().st_size,
                                                       compressed_sha256=file_digest(target))
            after = path.stat()
            require((before.st_dev, before.st_ino, before.st_size, before.st_mtime_ns, before.st_ctime_ns)
                    == (after.st_dev, after.st_ino, after.st_size, after.st_mtime_ns, after.st_ctime_ns)
                    and row['bytes'] == before.st_size, 'Source changed during packing: ' + name)
            row['sha256'] = result.hexdigest()
            manifest['files'].append(row)
        validate_manifest(manifest)
        (owned / 'manifest.json').write_text(json.dumps(manifest, indent=2, ensure_ascii=False, allow_nan=False) + '\n')
        verify(owned)
        require(not output.exists() and not output.is_symlink(), 'Preserve an existing archive')
        os.rename(owned, output)
    return manifest


def restore(archive, output):
    archive = Path(archive).absolute()
    require(archive.is_dir() and not archive.is_symlink(), 'Use a regular archive directory')
    archive, output = archive.resolve(), new_output(output)
    require(not output.is_relative_to(archive),
            'Restore only to a new directory outside the archive')
    with tempfile.TemporaryDirectory(prefix='.teaql_evidence_restore_', dir=output.parent) as temporary:
        owned = Path(temporary) / 'restored'
        owned.mkdir()
        manifest = verify(archive, owned)
        require(not output.exists() and not output.is_symlink(), 'Preserve an existing restoration')
        os.rename(owned, output)
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    commands = parser.add_subparsers(dest='command', required=True)
    create = commands.add_parser('pack', allow_abbrev=False)
    create.add_argument('--source', type=Path, required=True)
    create.add_argument('--output', type=Path, required=True)
    create.add_argument('--exclude-path', action='append', default=[])
    create.add_argument('--chunk-bytes', type=int, default=MAX_CHUNK)
    for name in ['verify', 'restore']:
        command = commands.add_parser(name, allow_abbrev=False)
        command.add_argument('--archive', type=Path, required=True)
        if name == 'restore':
            command.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    if args.command == 'pack':
        value = pack(args.source, args.output, args.exclude_path, args.chunk_bytes)
    elif args.command == 'verify':
        value = verify(args.archive)
    else:
        value = restore(args.archive, args.output)
    print(json.dumps(dict(command=args.command, files=len(value['files']), objects=len(value['objects']),
                          raw_bytes=sum(row['bytes'] for row in value['files']),
                          compressed_object_bytes=sum(row['compressed_bytes'] for row in value['objects'].values()))))


if __name__ == '__main__':
    main()
