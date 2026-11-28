"""Verify exact location restoration, unrelated/imported entries and failure preservation."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import historical_query_location as gate


def main():
    with tempfile.TemporaryDirectory(prefix='teaql_query_location_controls_') as temporary:
        owned = Path(temporary)
        checkout, origin, audit = owned / 'checkout', owned / 'origin', owned / 'audit'
        before, after = checkout / gate.ENTRY, origin / gate.ENTRY
        before.parent.mkdir(parents=True)
        after.parent.mkdir(parents=True)
        audit.mkdir()
        body = 'import json\nprint(json.dumps({"file":__file__,"body":"unchanged"}))\n'
        before.write_text(body)
        after.write_text(body)
        site = audit / 'sitecustomize.py'
        site.write_text('import sys,pathlib,os,json\n')
        record = gate.install(audit, checkout, origin)
        environment = dict(os.environ, PYTHONPATH=str(audit), PYTHONDONTWRITEBYTECODE='1')

        def run(path):
            return subprocess.run([sys.executable, '-B', *(['-O'] if sys.flags.optimize else []), str(path)],
                                  env=environment, text=True, capture_output=True)

        result = run(before)
        gate.require(result.returncode == 0 and not result.stderr and json.loads(result.stdout) ==
                     {'file': str(after), 'body': 'unchanged'}, 'Exact original main location was not restored')
        other = checkout / 'other.py'
        other.write_text(body)
        result = run(other)
        gate.require(result.returncode == 0 and json.loads(result.stdout)['file'] == str(other),
                     'An unrelated entry was relocated')
        other.write_text('import importlib.util\nspec=importlib.util.spec_from_file_location("borrowed",' +
                         repr(str(before)) + ')\nm=importlib.util.module_from_spec(spec)\nspec.loader.exec_module(m)\n')
        result = run(other)
        gate.require(result.returncode == 0 and json.loads(result.stdout)['file'] == str(before),
                     'An imported helper was treated as the original main entry')
        failure = 'raise RuntimeError("preserved failure")\n'
        before.write_text(failure)
        after.write_text(failure)
        result = run(before)
        gate.require(result.returncode != 0 and 'preserved failure' in result.stderr,
                     'A location adapter swallowed a source failure')
        before.write_text(body)
        after.write_text('changed')
        try:
            gate.install(audit, checkout, origin)
        except ValueError:
            pass
        else:
            raise ValueError('A changed original source was admitted')
        gate.require(record['source_sha256'] == hashlib.sha256(body.encode()).hexdigest(),
                     'Location source identity changed')
    gate.require(not owned.exists(), 'Owned location controls survived')
    print(json.dumps({'optimized': bool(sys.flags.optimize), 'exact_location_and_source_verified': True,
                      'unrelated_and_imported_entries_unchanged': True, 'source_failure_preserved': True,
                      'changed_source_rejected': True, 'owned_outputs_removed': True}))


if __name__ == '__main__':
    main()
