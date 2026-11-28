"""Observe unchanged locked Core E paths in an owned Rust workspace."""
import argparse
import gzip
import json
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile

from run_generator_compiler import ROOT, load_worker

COMMIT = 'ebbc6c3ef3f241e4f35f4db997944fe31853cc51'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output-directory', type=Path, required=True)
    args = parser.parse_args()
    job = load_worker()
    destination = args.output_directory.resolve()
    job.require(not destination.exists() and bool(os.environ.get('CC')),
                'Use a new receipt directory and the activated pinned toolchain')
    reference = ROOT / '.reference/teaql_rs_8_2_0'
    fixture = ROOT / 'tests/parity/eval_location_8_2_0_original.rs'

    def git(*args):
        return subprocess.check_output(['git', '-C', str(reference), *args], text=True).strip()

    job.require(git('rev-parse', 'HEAD') == COMMIT and not git('status', '--porcelain'),
                'Use only the exact clean locked reference')
    names = git('ls-files', '*.rs', 'Cargo.lock').splitlines()
    hashes = {name: job.sha((reference / name).read_bytes()) for name in names}
    destination.mkdir()
    record = dict(schema='teaql.cpp.m6_eval_location_original.v1', complete=False,
        commit=COMMIT, source_sha256=hashes, fixture_sha256=job.sha(fixture.read_bytes()),
        driver_sha256=job.sha(Path(__file__).read_bytes()),
        rustc_version=subprocess.check_output(['rustc', '-Vv'], text=True),
        initial_free_bytes=shutil.disk_usage(ROOT).free, steps=[])

    def save():
        (destination / 'report.json').write_text(json.dumps(record, indent=2) + '\n')

    save()
    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_eval_location_original_') as temporary:
            owned = Path(temporary)
            environment = dict(os.environ, CARGO_TARGET_DIR=str(owned / 'target'), CARGO_INCREMENTAL='0',
                CARGO_PROFILE_DEV_DEBUG='0', CARGO_PROFILE_TEST_DEBUG='0',
                CARGO_PROFILE_DEV_DEBUG_ASSERTIONS='true', CARGO_PROFILE_TEST_DEBUG_ASSERTIONS='true',
                TEAQL_LOG_ENDPOINT='off')

            def run(label, argv):
                result = job.run_owned(argv, cwd=owned, env=environment, timeout=1200)
                (destination / (label + '.stdout')).write_text(result.stdout)
                (destination / (label + '.stderr')).write_text(result.stderr)
                record['steps'].append(dict(label=label, command=list(map(str, argv)),
                    exit_code=result.returncode, stdout_sha256=job.sha(result.stdout.encode()),
                    stderr_sha256=job.sha(result.stderr.encode())))
                save()
                job.require(result.returncode == 0, 'Original command failed: ' + label)
                return result.stdout

            archive = owned / 'source.tar'
            run('archive', ['git', '-C', str(reference), 'archive', '--output=' + str(archive), COMMIT])
            with tarfile.open(archive) as source:
                source.extractall(owned, filter='data')
            archive.unlink()
            observer = owned / 'teaql-core/examples/cpp_eval_location.rs'
            observer.parent.mkdir(exist_ok=True)
            observer.write_bytes(fixture.read_bytes())
            manifest = owned / 'teaql-core/Cargo.toml'
            addition = '\n[[example]]\nname="cpp_eval_location"\npath="examples/cpp_eval_location.rs"\n'
            manifest.write_text(manifest.read_text() + addition)
            try:
                run('build', ['cargo', 'build', '-p', 'teaql-core', '--example', 'cpp_eval_location',
                              '--locked', '--offline', '-j', '4'])
                output = run('observe', [owned / 'target/debug/examples/cpp_eval_location'])
                observations = job.strict_json(output)
                expected_ids = [f'{case}/{phase}/{profile}/{mode}' for case in range(18)
                    for phase in ['original', 'marked'] for profile in ['camelCase', 'snake_case', 'PascalCase']
                    for mode in ['path', 'direct']]
                job.require(type(observations) is list and [v['id'] for v in observations] == expected_ids,
                            'Require every complete fixed public Core observation')
                (destination / 'observations.json.gz').write_bytes(gzip.compress(output.encode(), mtime=0))
                (destination / 'observe.stdout').unlink()
                tests = run('unchanged_tests', ['cargo', 'test', '-p', 'teaql-core', '--lib',
                    'eval_location::tests::', '--locked', '--offline', '-j', '4'])
                job.require('test result: ok. 9 passed; 0 failed; 0 ignored;' in tests,
                            'Require all nine unchanged eval_location unit tests')
                record.update(complete=True, observation_count=len(observations), unchanged_tests_passed=9,
                    observations_sha256=job.sha((destination / 'observations.json.gz').read_bytes()),
                    binary_sha256=job.sha((owned / 'target/debug/examples/cpp_eval_location').read_bytes()))
            finally:
                record['original_sources_unchanged'] = all(
                    job.sha((owned / name).read_bytes()) == checksum for name, checksum in hashes.items())
                record['manifest_change_is_only_example_registration'] = manifest.read_text() == (
                    (reference / 'teaql-core/Cargo.toml').read_text() + addition)
                record['owned_file_bytes_removed'] = sum(p.stat().st_size for p in owned.rglob('*') if p.is_file())
    finally:
        record.update(owned_tree_removed=owned is None or not owned.exists(),
                      reference_still_clean=not git('status', '--porcelain'))
        save()
    job.require(all(record.get(name) is True for name in ['complete', 'original_sources_unchanged',
        'manifest_change_is_only_example_registration', 'owned_tree_removed', 'reference_still_clean']),
        'Require original source integrity and cleanup')
    print(json.dumps({k: record[k] for k in ['observation_count', 'unchanged_tests_passed', 'owned_file_bytes_removed']}))


if __name__ == '__main__':
    main()
