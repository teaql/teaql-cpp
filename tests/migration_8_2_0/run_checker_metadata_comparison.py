"""Compare actual locked and candidate Java metadata implementations in isolated classpaths."""
import argparse
import gzip
import json
import os
from pathlib import Path
import shutil
import tempfile

from run_generator_compiler import ROOT, BASE, PRODUCER, REFERENCE, load_worker


def require_same(original, candidate):
    job = load_worker()
    job.require(type(original) is str and type(candidate) is str and bool(original)
                and original == candidate, 'Require every exact original metadata byte and decision')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--receipt', type=Path, required=True)
    parser.add_argument('--model', type=Path, action='append', required=True)
    args = parser.parse_args()
    job = load_worker()
    receipt = args.receipt.resolve()
    job.require(not receipt.exists() and receipt.parent.is_dir(), 'Preserve all metadata comparisons')
    models = [path.resolve() for path in args.model]
    job.require(len(set(models)) == len(models) and all(path.is_file() and not path.is_symlink()
                for path in models), 'Use distinct retained model files')
    source = Path(__file__).with_name('checker_presentation_metadata_probe.java')
    record = dict(schema='teaql.cpp.checker_metadata_comparison.v1', complete=False,
        source_sha256=job.sha(source.read_bytes()), driver_sha256=job.sha(Path(__file__).read_bytes()),
        models_sha256={str(path): job.sha(path.read_bytes()) for path in models}, steps=[],
        initial_free_bytes=shutil.disk_usage(ROOT).free, whole_goal_complete=False)

    def save():
        receipt.write_text(json.dumps(record, indent=2, ensure_ascii=False) + '\n')

    owned = None
    save()
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_checker_metadata_compare_') as directory:
            owned = Path(directory)
            outputs = {}
            for role, repository, cache in [('original', REFERENCE, 'm6_original_generator_classpath.txt'),
                                            ('candidate', PRODUCER, 'm6_current_generator_classpath.txt')]:
                paths = [repository / 'model/target/classes', repository / 'generator/target/classes']
                paths += [Path(path) for path in (BASE / cache).read_text().strip().split(os.pathsep)
                          if '/io/teaql/codegen-core/' not in path]
                paths = list(dict.fromkeys(paths))
                job.require(all(path.exists() for path in paths), 'Require prepared, separate reactor artifacts')
                classes = owned / role
                classes.mkdir()
                classpath = os.pathsep.join(map(str, paths))
                record[role + '_artifacts'] = {str(path): job.artifact_sha(path) for path in paths}
                outputs[role] = []
                commands = [('compile', [shutil.which('javac'), '-cp', classpath, '-d', str(classes), str(source)])]
                commands += [(str(index), [shutil.which('java'), '-cp', os.pathsep.join([str(classes), classpath]),
                    'com.skynet.codegenerator.cpp.CheckerPresentationMetadataProbe', str(model), role])
                    for index, model in enumerate(models)]
                for label, argv in commands:
                    result = job.run_owned(argv, cwd=ROOT, env=dict(os.environ), timeout=300)
                    record['steps'].append(dict(role=role, label=label, command=argv,
                        exit_code=result.returncode, stdout_sha256=job.sha(result.stdout.encode()), stderr=result.stderr))
                    save()
                    job.require(result.returncode == 0, 'Metadata comparison failed: ' + role + '/' + label)
                    if label != 'compile':
                        values = job.strict_json(result.stdout)
                        job.require(type(values) is list and len(values) == 13,
                                    'Require complete plain/localized/collision/version observations')
                        outputs[role].append(result.stdout)
            for original, candidate in zip(outputs['original'], outputs['candidate']):
                require_same(original, candidate)
            for role in ['original', 'candidate']:
                job.require(all(job.artifact_sha(Path(path)) == checksum
                    for path, checksum in record[role + '_artifacts'].items()),
                    'Keep each separate Java artifact set unchanged during comparison')
            raw = json.dumps(outputs, ensure_ascii=False).encode()
            receipt.with_suffix('.observations.json.gz').write_bytes(gzip.compress(raw, mtime=0))
            job.require(all(job.sha(path.read_bytes()) == checksum for path, checksum in
                [(Path(name), checksum) for name, checksum in record['models_sha256'].items()]),
                'Keep every compared model unchanged')
            record.update(complete=True, model_count=len(models), records_compared=len(models) * 13)
    except BaseException as error:
        record['error'] = type(error).__name__ + ': ' + str(error)
        raise
    finally:
        record['owned_tree_removed'] = owned is not None and not owned.exists()
        save()
    print(json.dumps(dict(complete=True, model_count=len(models), records_compared=record['records_compared'])))


if __name__ == '__main__':
    main()
