"""Bind real service packages to retained single-model original observations."""
import argparse
import base64
import json
import os
from pathlib import Path
import re
import tempfile

from run_generator_compiler import ROOT, load_worker
from generated_library_contract import library_directory


def require(condition, message):
    if not condition:
        raise ValueError(message)


def formal_inputs(generation, generated):
    job = load_worker()
    parent_bytes = Path(generation).read_bytes()
    parent = job.strict_json(parent_bytes)
    require(parent.get('schema') == 'teaql.cpp.m6_current_compiler_probe.v1'
        and parent.get('complete') is True and parent.get('through_service') is True
        and parent.get('scope') == 'cpp-lib-core'
        and parent.get('owned_directory_removed') is True,
        'Require a complete real service library job, not an emitter replay')
    library_directory(generated, parent['generated_sources'], current=True)
    worker_bytes = Path(parent['worker_receipt']).read_bytes()
    worker = job.strict_json(worker_bytes)
    require(job.sha(worker_bytes) == parent['worker_receipt_sha256']
        and worker.get('schema') == job.NATIVE_CAPABILITIES
        and worker.get('worker_sha256') == parent['worker_sha256'] == job.sha(Path(job.__file__).read_bytes())
        and worker.get('complete') is True and worker.get('outcome') == 'resolved'
        and worker.get('owned_directory_removed') is True
        and worker.get('publication_directory_removed') is True
        and worker.get('source_format') == 'source_package'
        and worker['cpp_sources'] == parent['generated_sources']
        and worker['original_sources_before'] == worker['original_sources_after'],
        'Preserve the complete original compilation and published C++ manifest')
    references = dict(reference_generator='2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7',
                      runtime_reference='ebbc6c3ef3f241e4f35f4db997944fe31853cc51')
    require(worker['references_before'] == worker['references_after'] == references,
            'The formal service must use the exact locked pair')
    model = Path(parent['model']).read_bytes()
    package = base64.b64decode(worker['source_package_bytes_base64'], validate=True)
    source = job.strict_json(package)
    require(type(source) is dict and set(source) == {'schema', 'entrance_file', 'files'}
        and source['schema'] == 'teaql.model_source_package.v1'
        and source['entrance_file'] == 'models/main.xml'
        and type(source['files']) is dict and set(source['files']) == {'models/main.xml'},
        'This bridge qualifies the explicit single-file service fixture only')
    entrance = source['files']['models/main.xml']
    require(type(entrance) is str, 'The entrance must use canonical Base64 text')
    decoded = base64.b64decode(entrance, validate=True)
    require(base64.b64encode(decoded).decode('ascii') == entrance and decoded == model
        and job.sha(model) == parent['model_sha256']
        and job.sha(package) == worker['model_sha256'] == parent['compiler_source_package_sha256'],
        'Keep separate raw XML and exact package hashes and their byte relationship')
    resolution = worker['resolution_document']
    require(resolution['schema'] == job.NATIVE_CONFIGURATION
        and resolution['projection_resolution']['model_sha256'] == worker['model_sha256']
        and resolution['projection_resolution']['compiler_lock_sha256'] == job.sha(
            (json.dumps(parent['toolchain'], indent=2) + '\n').encode())
        and resolution['entities'] == worker['configuration']
        and resolution['native_metadata'] == worker['native_metadata']
        and resolution['scalar_types'] == worker['scalar_types'],
        'Compiler facts must retain the actual package and toolchain binding')
    return parent, worker, package


def expected_source_comment_copy(text, old_name, entrance):
    pattern = re.compile(r'^([ \t]*// @source )' + re.escape(old_name) + r'(:[0-9]+)(\r?)$', re.M)
    return pattern.sub(lambda match: match[1] + entrance + match[2] + match[3], text)


def validate_bridge(record, parent, worker, oracle, oracle_bytes, generation_bytes):
    job = load_worker()
    require(type(record) is dict and record.get('schema') == 'teaql.cpp.service_source_package_binding.v1'
        and record.get('complete') is True and record.get('owned_directory_removed') is True
        and record.get('semantic_result_normalization') is False
        and record.get('whole_goal_complete') is False
        and record.get('driver_sha256') == job.sha(Path(__file__).read_bytes())
        and record.get('generation_sha256') == job.sha(generation_bytes)
        and record.get('worker_sha256') == parent['worker_receipt_sha256']
        and record.get('oracle_sha256') == job.sha(oracle_bytes)
        and record.get('model_sha256') == parent['model_sha256'] == oracle['model_sha256']
        and record.get('package_sha256') == worker['model_sha256'],
        'Require the exact complete bridge with separate original/package identities')
    require(oracle['complete'] is True and oracle['outcome'] == 'resolved'
        and oracle['owned_directory_removed'] is True and oracle['publication_directory_removed'] is True
        and oracle['source_format'] == 'xml'
        and oracle['original_sources_before'] == oracle['original_sources_after']
        and oracle['references_before'] == oracle['references_after'] == worker['references_before']
        and all(oracle[key] == worker[key] for key in ['configuration', 'native_metadata', 'scalar_types']),
        'The retained original and current package must expose identical compiler facts')
    before, after = oracle['original_sources_before'], worker['original_sources_before']
    require(set(before) == set(after), 'Source packaging must not add or remove original implementation')
    changed = sorted(name for name in before if before[name] != after[name])
    require(type(record.get('source_changes')) is dict and set(record['source_changes']) == set(changed)
        and record.get('raw_input_name') == Path(oracle['model_path']).name
        and record.get('package_entrance') == 'models/main.xml',
        'Retain every actual changed source and exact source identity')
    for name in changed:
        row = record['source_changes'][name]
        require(type(row) is dict and set(row) == {'before', 'after'}
            and all(type(row[key]) is str for key in row)
            and job.sha(row['before'].encode()) == before[name]
            and job.sha(row['after'].encode()) == after[name]
            and expected_source_comment_copy(row['before'], record['raw_input_name'],
                                             record['package_entrance']) == row['after'],
            'Only actual @source comment path text may change: ' + name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--generation', type=Path, required=True)
    parser.add_argument('--generated', type=Path, required=True)
    parser.add_argument('--oracle', type=Path, required=True)
    parser.add_argument('--receipt', type=Path, required=True)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    parent, worker, package = formal_inputs(args.generation, args.generated)
    job = load_worker()
    oracle_bytes = args.oracle.read_bytes()
    oracle = job.strict_json(oracle_bytes)
    if args.check:
        validate_bridge(job.strict_json(args.receipt.read_bytes()), parent, worker, oracle,
                        oracle_bytes, args.generation.read_bytes())
        print('Verified service source-package binding; no runtime execution claimed')
        return
    require(not args.receipt.exists(), 'Preserve previous source-package binding evidence')
    record = dict(schema='teaql.cpp.service_source_package_binding.v1', complete=False,
        driver_sha256=job.sha(Path(__file__).read_bytes()),
        generation_sha256=job.sha(args.generation.read_bytes()),
        worker_sha256=parent['worker_receipt_sha256'], oracle_sha256=job.sha(oracle_bytes),
        model_sha256=parent['model_sha256'], package_sha256=worker['model_sha256'],
        raw_input_name=Path(oracle['model_path']).name, package_entrance='models/main.xml',
        source_changes={}, steps=[], semantic_result_normalization=False, whole_goal_complete=False)

    def save():
        args.receipt.write_text(json.dumps(record, indent=2) + '\n')

    def run(label, command):
        result = job.run_owned(command, cwd=ROOT, env=dict(os.environ), timeout=180)
        record['steps'].append(dict(label=label, command=list(map(str, command)),
            exit_code=result.returncode, stdout=result.stdout, stderr=result.stderr))
        save()
        require(result.returncode == 0, 'Original source reproduction failed: ' + label)

    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_service_source_binding_') as temporary:
            owned = Path(temporary)
            original_command = parent['capabilities']['reference_generator']['command']
            require(original_command[1] == '-cp' and original_command[-1] == 'CppReferenceModel',
                    'Use the actual original bridge capability')
            paths = original_command[2].split(os.pathsep)
            artifacts = parent['capabilities']['artifacts']
            for path in paths[1:]:
                require(job.artifact_sha(Path(path)) == artifacts[path], 'Original classpath changed')
            classes = owned / 'classes'
            compile_step = next(step for step in parent['steps'] if step['label'] == 'original_bridge_compile')
            command = list(compile_step['command'])
            command[command.index('-d') + 1] = str(classes)
            run('recompile_exact_original_bridge', command)
            require(job.artifact_sha(classes) == artifacts[paths[0]], 'Original bridge class bytes differ')
            raw = owned / record['raw_input_name']
            raw.write_bytes(Path(parent['model']).read_bytes())
            packed = owned / 'source_package.json'
            packed.write_bytes(package)
            for label, model, extra in [('raw', raw, []), ('package', packed, ['--source-package'])]:
                run('reproduce_' + label, [original_command[0], '-cp',
                    os.pathsep.join([str(classes), *paths[1:]]), 'CppReferenceModel', str(model),
                    str(owned / label), str(owned / (label + '_inventory.json')),
                    '--semantic-storage', '--native-metadata', *extra])
            for label, reference in [('raw', oracle), ('package', worker)]:
                require(job.file_manifest(owned / label) == reference['original_sources_before'],
                        'Reproduced original sources differ from the actual compilation: ' + label)
            for path in paths[1:]:
                require(job.artifact_sha(Path(path)) == artifacts[path], 'Original classpath changed during reproduction')
            for name in sorted(worker['original_sources_before']):
                if oracle['original_sources_before'][name] != worker['original_sources_before'][name]:
                    record['source_changes'][name] = {
                        'before': (owned / 'raw' / name).read_text(),
                        'after': (owned / 'package' / name).read_text()}
            record['owned_bytes_removed'] = sum(path.stat().st_size for path in owned.rglob('*') if path.is_file())
        record['owned_directory_removed'] = not owned.exists()
        record['complete'] = True
        validate_bridge(record, parent, worker, oracle, oracle_bytes, args.generation.read_bytes())
    except BaseException as error:
        record['complete'] = False
        record['error'] = type(error).__name__ + ': ' + str(error)
        raise
    finally:
        record['owned_directory_removed'] = owned is None or not owned.exists()
        save()
    print(json.dumps(dict(complete=True, changed_comment_files=len(record['source_changes']),
                         owned_bytes_removed=record['owned_bytes_removed'])))


if __name__ == '__main__':
    main()
