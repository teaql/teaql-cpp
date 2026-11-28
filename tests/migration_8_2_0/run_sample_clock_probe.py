"""Own the retained test-only clock shim for one current qualification command."""
import argparse
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile

from run_generator_compiler import ROOT, load_worker


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--receipt', type=Path, required=True)
    parser.add_argument('command', nargs=argparse.REMAINDER)
    args = parser.parse_args()
    job = load_worker()
    command = args.command[1:] if args.command[:1] == ['--'] else args.command
    job.require(bool(command), 'An explicit qualification command is required')
    receipt = args.receipt.resolve()
    job.require(not receipt.exists() and receipt.parent.is_dir(), 'Preserve clock run receipts')
    job.require(not os.environ.get('LD_PRELOAD')
                and not os.environ.get('TEAQL_TEST_SAMPLE_WALL_MILLIS'),
                'Start from an unmodified process clock environment')
    compiler = Path(shutil.which('clang++')).resolve()
    source = ROOT / 'tests/support/fixed_sample_clock.cpp'
    record = dict(schema='teaql.cpp.current_sample_clock_run.v1', complete=False,
                  driver_source=Path(__file__).read_text(), clock_source=str(source),
                  clock_source_sha256=job.sha(source.read_bytes()), compiler=str(compiler),
                  compiler_sha256=job.sha(compiler.read_bytes()), steps=[],
                  whole_goal_complete=False)
    owned = None

    def save():
        receipt.write_text(json.dumps(record, indent=2) + '\n')

    def run(label, argv, environment, timeout):
        result = job.run_owned(argv, cwd=ROOT, env=environment, timeout=timeout)
        record['steps'].append(dict(label=label, command=list(map(str, argv)),
            exit_code=result.returncode, stdout=result.stdout, stderr=result.stderr))
        save()
        print(label, result.returncode, flush=True)
        job.require(result.returncode == 0, 'Clock qualification command failed: ' + label)
        return result

    try:
        job.require(shutil.disk_usage(ROOT).free >= 3 * 1024**3, 'Insufficient owned probe space')
        with tempfile.TemporaryDirectory(prefix='teaql_sample_clock_8_2_0_') as directory:
            owned = Path(directory)
            record['owned_directory'] = directory
            save()
            version = run('clock_compiler_version', [compiler, '--version'], dict(os.environ), 30)
            job.require(version.stdout.startswith('clang version 23.1.3 '),
                        'Use the pinned compiler for current clock qualification')
            library = owned / 'libsample_clock.so'
            run('clock_compile', [compiler, '-std=c++20', '-shared', '-fPIC', '-O2', '-g0',
                source, '-o', library], dict(os.environ), 120)
            record['clock_binary_sha256'] = job.sha(library.read_bytes())
            record['clock_binary_bytes_removed'] = library.stat().st_size
            environment = dict(os.environ, LD_PRELOAD=str(library))
            run('qualification', command, environment, 2400)
            record['complete'] = True
    finally:
        record['owned_directory_removed'] = owned is None or not owned.exists()
        save()


if __name__ == '__main__':
    main()
