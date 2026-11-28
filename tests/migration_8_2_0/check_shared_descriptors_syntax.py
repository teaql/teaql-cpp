"""Check affected translation units with their actual pinned native compile flags."""
import argparse
import concurrent.futures
import gzip
import json
from pathlib import Path
import shlex
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('sources', nargs='+')
    args = parser.parse_args()
    rows = json.loads((ROOT / 'build_native_current/compile_commands.json').read_text())
    def check(name):
        matches = [row for row in rows if Path(row['file']).resolve() == (ROOT / name).resolve()]
        if not matches:
            return {'source': name, 'command': [], 'exit_code': 2, 'stdout': '',
                    'stderr': 'error: No actual native compile command: ' + name}
        row = matches[0]
        command = []
        skip = False
        for part in shlex.split(row['command']):
            if skip:
                skip = False
                continue
            if part in ['-o', '-MT', '-MF']:
                skip = True
                continue
            if part not in ['-c', '-MD', '-MMD']:
                command.append(part)
        command += ['-fsyntax-only', '-ferror-limit=6']
        result = subprocess.run(command, cwd=row['directory'], text=True, capture_output=True)
        return {'source': name, 'command': command, 'exit_code': result.returncode,
                'stdout': result.stdout, 'stderr': result.stderr}
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        results = list(pool.map(check, args.sources))
    args.output.write_bytes(gzip.compress((json.dumps(results, indent=2) + '\n').encode(), mtime=0))
    for row in results:
        print(row['source'], 'exit', row['exit_code'])
        if row['exit_code']:
            print('\n'.join(line for line in row['stderr'].splitlines() if 'error:' in line))
    raise SystemExit(any(row['exit_code'] for row in results))


if __name__ == '__main__':
    main()
