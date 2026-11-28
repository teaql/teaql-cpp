"""Exercise original read-view isolation under ordinary and optimized Python."""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import historical_query_read_view as gate


def rejected(callback):
    try:
        callback()
    except (ValueError, TypeError, KeyError, OSError):
        return
    raise ValueError('An invalid original read view was accepted')


def main():
    spec = importlib.util.spec_from_file_location('imported_original_read_view', Path(gate.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    count = 0
    with tempfile.TemporaryDirectory(prefix='teaql_original_read_view_controls_') as temporary:
        owned = Path(temporary)
        for index, module in enumerate([gate, imported]):
            directory = owned / str(index)
            directory.mkdir()
            origin = directory / 'origin'
            origin.mkdir()
            logical, untouched, source = origin / 'fixture.txt', origin / 'untouched.txt', directory / 'original.txt'
            logical.write_text('current')
            untouched.write_text('unrelated')
            source.write_text('original')
            audit = directory / 'audit'
            audit.mkdir()
            site = audit / 'sitecustomize.py'
            site.write_text('import pathlib,json\n')
            files = {'fixture.txt': {'path': str(source), 'sha256': hashlib.sha256(b'original').hexdigest()}}
            record = module.install(audit, origin, files)
            gate.require(record['source_sha256'] == hashlib.sha256(record['source'].encode()).hexdigest(),
                         'The actual original read adapter must be identified')
            probe = directory / 'probe.py'
            probe.write_text('''from pathlib import Path
import json,sys
logical,untouched,source=map(Path,sys.argv[1:])
values={'text':logical.read_text(),'bytes':logical.read_bytes().decode(),'untouched':untouched.read_text()}
try:
    logical.open('invalid')
except ValueError:
    values['invalid_mode_rejected']=True
with logical.open('r+') as stream:
    values['update_reads_current']=stream.read()
    stream.seek(0)
    stream.write('changed')
logical.write_text('written')
values['source_unchanged']=source.read_text()=='original'
print(json.dumps(values))
''')
            command = [sys.executable, '-B', *(['-O'] if sys.flags.optimize else []), str(probe),
                       str(logical), str(untouched), str(source)]
            result = subprocess.run(command, env=dict(os.environ, PYTHONPATH=str(audit),
                PYTHONDONTWRITEBYTECODE='1'), text=True, capture_output=True)
            gate.require(result.returncode == 0 and not result.stderr and json.loads(result.stdout) == {
                'text': 'original', 'bytes': 'original', 'untouched': 'unrelated',
                'invalid_mode_rejected': True, 'update_reads_current': 'current', 'source_unchanged': True},
                'Read redirection changed unrelated reads, writes, modes or original bytes')
            gate.require(logical.read_text() == 'written' and source.read_text() == 'original',
                         'Original read views must preserve ordinary writes and immutable original inputs')
            for value in [
                {},
                {'/absolute.txt': files['fixture.txt']},
                {'../escape.txt': files['fixture.txt']},
                {'fixture.txt': {'path': str(source), 'sha256': '0' * 64}},
                {'fixture.txt': {'path': str(directory / 'missing'), 'sha256': files['fixture.txt']['sha256']}},
            ]:
                rejected(lambda: module.install(audit, origin, value))
                count += 1
            source.write_text('corrupted')
            rejected(lambda: module.install(audit, origin, files))
            count += 1
            rejected(lambda: module.install(directory / 'missing_audit', origin,
                {'fixture.txt': {'path': str(logical), 'sha256': hashlib.sha256(b'written').hexdigest()}}))
            count += 1
    gate.require(not owned.exists(), 'Original read-view controls retained disposable files')
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'direct_and_imported': True,
                      'invalid_views_rejected': count, 'reads_and_writes_isolated': True,
                      'source_failures_preserved': True, 'owned_outputs_removed': True}))


if __name__ == '__main__':
    main()
