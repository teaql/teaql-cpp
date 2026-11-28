"""Expose original read-only file bytes at archived logical source locations."""
import hashlib
from pathlib import Path


def require(condition, message):
    if not condition:
        raise ValueError(message)


def install(directory, origin, files):
    directory, origin = Path(directory), Path(origin)
    mapping = {}
    for relative, item in files.items():
        name = Path(relative)
        require(not name.is_absolute() and '..' not in name.parts, 'The original read view needs relative file names')
        source = Path(item['path'])
        require(source.is_file() and hashlib.sha256(source.read_bytes()).hexdigest() == item['sha256'],
                'Original read-view bytes differ: ' + relative)
        mapping[str(origin / name)] = str(source)
    require(mapping, 'An explicit nonempty original read view is required')
    site = directory / 'sitecustomize.py'
    require(site.is_file(), 'Install actual-input auditing before the original read view')
    code = '''
_teaql_original_path_open = pathlib.Path.open
_teaql_original_read_view = MAPPING
def _teaql_original_read(self, mode='r', *args, **kwargs):
    selected = _teaql_original_read_view.get(str(self)) if isinstance(mode, str) and not any(c in mode for c in 'wax+') else None
    path = pathlib.Path(selected) if selected is not None else self
    return _teaql_original_path_open(path, mode, *args, **kwargs)
pathlib.Path.open = _teaql_original_read
'''.replace('MAPPING', repr(mapping))
    with site.open('a') as output:
        output.write(code)
    return {'source': code, 'source_sha256': hashlib.sha256(code.encode()).hexdigest(),
            'inputs': files, 'scope': 'Exact original read-only bytes; unrelated reads and all writes retain their paths'}
