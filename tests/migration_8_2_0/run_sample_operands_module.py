"""Execute a current generated adapter through the actual SQLite named module."""
import argparse
import json
import os
from pathlib import Path
import shlex
import tempfile

from run_generator_compiler import ROOT, BASE, load_worker
from generated_library_contract import library_directory
from generated_query_observation_sources import current_sources
from run_generated_workflow import generation_reference


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--receipt', type=Path, required=True)
    args = parser.parse_args()
    job = load_worker()
    receipt = args.receipt.resolve()
    job.require(not receipt.exists() and receipt.parent.is_dir(), 'Preserve every module-consumer attempt')
    generation = BASE / 'm6_sample_operands_bool_optional_observed_emission.json'
    emitted = job.strict_json(generation.read_bytes())
    generated = BASE / 'm6_sample_operands_bool_optional_observed_cpp'
    job.require(emitted['complete'] is True and emitted['owned_directory_removed'] is True
        and emitted['generated_sources'] == job.file_manifest(generated), 'Use the exact sealed current publication')
    generation_reference(generation, emitted)
    library = library_directory(generated, emitted['generated_sources'], current=True)
    source = ROOT / 'tests/parity/sample_operands_module_8_2_0_probe.cpp'
    build = ROOT / 'build_modules_native'
    entries = job.strict_json((build / 'compile_commands.json').read_bytes())
    entry = next(row for row in entries if row['file'].endswith('/modules/tests/teaql_provider_sqlite_lookup.cpp'))
    command = shlex.split(entry['command'])
    index = command.index('-o')
    del command[index:index + 2]
    command = [word for word in command if word not in ['-c', entry['file']] and not word.startswith('@')]
    packages = ['teaql_provider_sqlite', 'teaql_runtime', 'teaql_sql', 'teaql_data_service',
                'teaql_core', 'teaql_async', 'teaql_memory']
    libraries = [build / name / ('lib' + name + '.a') for name in packages if name != 'teaql_async']
    modules = []
    for name in packages:
        pcm = build / 'modules/CMakeFiles' / (name + '_module.dir') / (name + '.pcm')
        modules.append(pcm)
        command.append('-fmodule-file=' + name + '=' + str(pcm))
        libraries.append(build / 'modules' / ('lib' + name + '_module.a'))
    libraries.append(ROOT / '.tools/toolchains/sqlite-3.53.2/lib_native/libsqlite3.a')
    job.require(all(path.is_file() for path in [*libraries, *modules]), 'Build all actual required module artifacts first')
    record = dict(schema='teaql.cpp.current_operand_module_consumer.v1', complete=False,
        production_sha256=current_sources(), source=str(source), source_sha256=job.sha(source.read_bytes()),
        driver_source=Path(__file__).read_text(), generation_sha256=job.sha(generation.read_bytes()),
        libraries_sha256={str(path): job.sha(path.read_bytes()) for path in libraries},
        modules_sha256={str(path): job.sha(path.read_bytes()) for path in modules}, steps=[], whole_goal_complete=False)

    def save():
        receipt.write_text(json.dumps(record, indent=2) + '\n')

    owned = None
    save()
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_operand_module_8_2_0_') as directory:
            owned = Path(directory)
            executable = owned / 'consumer'
            environment = dict(os.environ, TEAQL_LOG_ENDPOINT=str(owned / 'runtime.log'))
            commands = [('compile', [*command, '-I' + str(library / 'include'), str(source),
                '-Wl,--start-group', *map(str, libraries), '-Wl,--end-group', '-lpthread', '-ldl', '-lm',
                '-o', str(executable)]), ('execute', [str(executable)])]
            for label, argv in commands:
                result = job.run_owned(argv, cwd=build, env=environment, timeout=600)
                record['steps'].append(dict(label=label, command=list(map(str, argv)),
                    exit_code=result.returncode, stdout=result.stdout, stderr=result.stderr))
                save()
                job.require(result.returncode == 0, 'Actual generated module consumer failed: ' + label)
                if label == 'compile':
                    record['binary_sha256'] = job.sha(executable.read_bytes())
                    record['binary_bytes_removed'] = executable.stat().st_size
                else:
                    job.require(result.stdout == 'Imported generated query failure observation and Context cleanup passed\n',
                                'Require the complete executed generated module workflow')
            job.require(current_sources() == record['production_sha256']
                and job.sha(source.read_bytes()) == record['source_sha256']
                and job.file_manifest(generated) == emitted['generated_sources'], 'Preserve all actually executed module inputs')
            record['complete'] = True
    finally:
        record['owned_directory_removed'] = owned is None or not owned.exists()
        save()
    print(json.dumps(dict(complete=record['complete'], binary_bytes_removed=record['binary_bytes_removed'])))


if __name__ == '__main__':
    main()
