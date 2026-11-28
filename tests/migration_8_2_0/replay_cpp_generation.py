"""Replay the C++ emitter from sealed current compiler facts for development checks.

This is an explicit compiler-fixture replay, not a fresh formal compiler job.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile

from run_generator_compiler import ROOT, BASE, PRODUCER, load_worker


def reference_inputs(parent_bytes, worker_bytes, expected_sha256, model_bytes):
    job = load_worker()
    job.require(hashlib.sha256(parent_bytes).hexdigest() == expected_sha256,
                'The selected original compiler receipt changed')
    parent = job.strict_json(parent_bytes)
    worker = job.strict_json(worker_bytes)
    job.require(parent['complete'] is True and parent['owned_directory_removed'] is True
                and parent['worker_receipt_sha256'] == job.sha(worker_bytes),
                'Keep the complete original compiler execution and cleanup')
    expected = dict(reference_generator='2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7',
                    runtime_reference='ebbc6c3ef3f241e4f35f4db997944fe31853cc51')
    job.require(worker['complete'] is True and worker['outcome'] == 'resolved'
                and worker['references_before'] == worker['references_after'] == expected
                and worker['original_sources_before'] == worker['original_sources_after']
                and worker['owned_directory_removed'] is True
                and worker['publication_directory_removed'] is True,
                'Current original source identities and terminal success required')
    job.require(parent['model_sha256'] == worker['model_sha256'] == job.sha(model_bytes),
                'The replay must use the identical original model bytes')
    document = worker['resolution_document']
    job.require(document['schema'] == job.NATIVE_CONFIGURATION
                and document['projection_resolution']['model_sha256'] == job.sha(model_bytes),
                'Only complete current compiler metadata can drive this replay')
    lock_bytes = (json.dumps(parent['toolchain'], indent=2) + '\n').encode()
    job.require(document['projection_resolution']['compiler_lock_sha256'] == job.sha(lock_bytes),
                'Preserve the exact original compiler capability bytes')
    return parent, worker, lock_bytes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference', type=Path, required=True)
    parser.add_argument('--reference-sha256', required=True)
    parser.add_argument('--model', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--receipt', type=Path, required=True)
    args = parser.parse_args()
    job = load_worker()
    reference = args.reference.resolve()
    model, output, receipt = [path.resolve() for path in [args.model, args.output, args.receipt]]
    job.require(not output.exists() and not receipt.exists() and output != receipt,
                'Preserve previous replay output and receipts')
    job.require(output.parent.is_dir() and receipt.parent.is_dir(), 'Existing output parents required')
    parent_bytes = reference.read_bytes()
    worker_path = Path(job.strict_json(parent_bytes)['worker_receipt'])
    parent, worker, lock_bytes = reference_inputs(parent_bytes, worker_path.read_bytes(),
                                                args.reference_sha256, model.read_bytes())
    record = {'schema': 'teaql.cpp.m6_emitter_replay.v1', 'complete': False,
        'fresh_original_compilation': False, 'reference_receipt': str(reference),
        'reference_sha256': args.reference_sha256, 'model_sha256': job.sha(model.read_bytes()),
        'driver_source': Path(__file__).read_text(), 'steps': [],
        'optimized': bool(sys.flags.optimize), 'whole_goal_complete': False}

    def save():
        receipt.write_text(json.dumps(record, indent=2) + '\n')

    def run(label, command):
        result = job.run_owned(command, cwd=ROOT, env=dict(os.environ), timeout=300)
        record['steps'].append(dict(label=label, command=list(map(str, command)),
            exit_code=result.returncode, stdout=result.stdout, stderr=result.stderr))
        save()
        job.require(result.returncode == 0, 'Emitter replay failed: ' + label)

    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_current_cpp_emitter_') as temporary:
            owned = Path(temporary)
            classes = owned / 'classes'
            classes.mkdir()
            jars = (BASE / 'm6_current_generator_classpath.txt').read_text().strip().split(os.pathsep)
            paths = [PRODUCER / 'model/target/classes', PRODUCER / 'generator/target/classes',
                     *[Path(path) for path in jars if '/io/teaql/codegen-core/' not in path]]
            classpath = os.pathsep.join(map(str, paths))
            java = str(Path(shutil.which('java')).resolve())
            javac = str(Path(shutil.which('javac')).resolve())
            record['java_artifacts'] = {str(path): job.artifact_sha(path) for path in [Path(java), *paths]}
            run('current_bridge_compile', [javac, '-cp', classpath, '-d', str(classes),
                str(PRODUCER / 'tools/cpp_model_source/CppModelSource.java'),
                str(PRODUCER / 'tools/cpp_compiled_model/CppCompiledModel.java')])
            configuration, lock = owned / 'configuration.json', owned / 'compiler.json'
            configuration.write_text(json.dumps(worker['resolution_document']))
            lock.write_bytes(lock_bytes)
            run('current_cpp_emission', [java, '-cp', os.pathsep.join([str(classes), classpath]),
                'CppCompiledModel', str(model), str(output), '--rust-configuration=' + str(configuration),
                '--rust-toolchain-lock=' + str(lock),
                *(['--source-package'] if worker['source_format'] == 'source_package' else [])])
            record['generated_sources'] = job.file_manifest(output)
            job.require(record['generated_sources'], 'Emitter replay produced no source')
            record['complete'] = True
    except BaseException as error:
        record['error'] = type(error).__name__ + ': ' + str(error)
        raise
    finally:
        record['owned_directory_removed'] = owned is None or not owned.exists()
        save()


if __name__ == '__main__':
    main()
