"""Compile and execute generated metadata, field and identity contracts on native."""
import argparse
import json
import os
from pathlib import Path
import shlex
import sys
import tempfile

from run_generator_compiler import ROOT, load_worker
from replay_cpp_generation import reference_inputs
from module_factory_sources import current_sources
from generated_library_contract import library_directory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--generation', type=Path, required=True)
    parser.add_argument('--generated', type=Path, required=True)
    parser.add_argument('--namespace', required=True)
    parser.add_argument('--receipt', type=Path, required=True)
    parser.add_argument('--current-layout', action='store_true')
    args = parser.parse_args()
    job = load_worker()
    generation, generated, receipt = [path.resolve() for path in
                                    [args.generation, args.generated, args.receipt]]
    job.require(not receipt.exists() and receipt.parent.is_dir(), 'Preserve existing metadata receipts')
    job.require(args.namespace.isascii() and args.namespace.isidentifier(), 'A generated C++ namespace is required')
    cpp = job.strict_json(generation.read_bytes())
    job.require(cpp['complete'] is True and cpp['owned_directory_removed'] is True
                and cpp['generated_sources'] == job.file_manifest(generated),
                'Keep the actual generated C++ artifacts and complete emission receipt')
    library = library_directory(generated, cpp['generated_sources'], current=args.current_layout)
    original = Path(cpp['reference_receipt'])
    original_bytes = original.read_bytes()
    parent = job.strict_json(original_bytes)
    model = Path(parent['model'])
    _, worker, _ = reference_inputs(original_bytes, Path(parent['worker_receipt']).read_bytes(),
                                    cpp['reference_sha256'], model.read_bytes())
    ns = args.namespace
    job.require((library / 'include' / (ns + '.hpp')).is_file(), 'The declared generated umbrella is absent')
    calls = ''.join('        observation.add<' + ns + '::' + entity['type']
        + ', ' + ns + '::generated_detail::ModelFields<' + ns + '::' + entity['type']
        + '>>(*user_context, ' + json.dumps(entity['module']) + ', ' + json.dumps(entity['type']) + ');\n'
        for entity in worker['original_inventory']['entities'])
    source = ('#include <' + ns + '.hpp>\n#include "generated_metadata_8_2_0_observer.hpp"\n'
        '#include <iostream>\nint main() {\n'
        '    std::pmr::set_default_resource(std::pmr::null_memory_resource());\n'
        '    teaql::GlobalContext global;\n    auto user_context = global.make_user_context();\n'
        '    {\n        generated_metadata_8_2_0::Observation observation(user_context->memory_resource());\n'
        + calls + '        auto result = observation.finish();\n'
        '        std::cout << result.dump(user_context->memory_resource()) << "\\n";\n    }\n'
        '    user_context.reset();\n'
        '    if (global.live_user_bytes() != 0) { throw std::runtime_error("Generated metadata retained User memory"); }\n}\n')
    entry = next(row for row in job.strict_json((ROOT / 'build_native_current/compile_commands.json').read_bytes())
                 if row['file'].endswith('/tests/parity/derived_query_diagnostics_probe.cpp'))
    command = shlex.split(entry['command'])
    for flag in ['-o', '-MF', '-MT']:
        while flag in command:
            index = command.index(flag)
            del command[index:index + 2]
    command = [part for part in command if part not in ['-c', '-MD', entry['file']]]
    job.require(command[0] == str(ROOT / '.tools/toolchains/llvm-23.1.3/bin/clang++'),
                'Use the supported native compiler')
    libraries = [ROOT / 'build_native_current' / package / ('lib' + package + '.a')
                 for package in ['teaql_provider_sqlite', 'teaql_runtime', 'teaql_sql',
                                 'teaql_data_service', 'teaql_core', 'teaql_memory']]
    libraries.append(ROOT / '.tools/toolchains/sqlite-3.53.2/lib_native/libsqlite3.a')
    job.require(all(path.is_file() for path in libraries), 'Build every current native library before this probe')
    production = current_sources()
    record = dict(schema='teaql.cpp.m6_generated_metadata_execution.v1', complete=False,
        generation_receipt=str(generation), generation_sha256=job.sha(generation.read_bytes()),
        driver_source=Path(__file__).read_text(), source=source,
        observer_sha256=job.sha((ROOT / 'tests/support/generated_metadata_8_2_0_observer.hpp').read_bytes()),
        production_sha256=production, libraries={str(path): job.sha(path.read_bytes()) for path in libraries},
        steps=[], whole_goal_complete=False)

    def save():
        receipt.write_text(json.dumps(record, indent=2) + '\n')

    def run(label, argv, env=None):
        result = job.run_owned(argv, cwd=ROOT, env=dict(os.environ) if env is None else env, timeout=300)
        record['steps'].append(dict(label=label, command=list(map(str, argv)),
            exit_code=result.returncode, stdout=result.stdout, stderr=result.stderr))
        save()
        job.require(result.returncode == 0, 'Generated metadata execution failed: ' + label)
        return result.stdout

    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix='teaql_generated_metadata_8_2_0_') as temporary:
            owned = Path(temporary)
            unit, executable = owned / 'probe.cpp', owned / 'probe'
            unit.write_text(source)
            run('format_wrapper', [ROOT / '.tools/clang-format/bin/clang-format',
                '--style=file:' + str(ROOT / '.clang-format'), '--Werror', '-i', unit])
            record['formatted_source'] = unit.read_text()
            run('current_cpp_compile', [*command, '-I' + str(library / 'include'),
                '-I' + str(ROOT / 'tests/support'), str(unit), '-Wl,--start-group',
                *map(str, libraries), '-Wl,--end-group', '-pthread', '-ldl', '-lm', '-o', str(executable)])
            record['binary_sha256'] = job.sha(executable.read_bytes())
            record['binary_bytes_removed'] = executable.stat().st_size
            output = run('current_cpp_execute', [executable],
                         env=dict(os.environ, TEAQL_LOG_ENDPOINT=str(owned / 'runtime.log')))
            actual = job.strict_json(output)
            expected = dict(configuration=worker['configuration'], native_metadata=worker['native_metadata'])
            record['actual'] = actual
            record['expected'] = expected
            job.require(json.dumps(actual, sort_keys=True) == json.dumps(expected, sort_keys=True),
                        'Compare complete original metadata and actual compiled C++ observations without normalization')
            job.require(production == current_sources(), 'The current production source changed during the probe')
            record.update(complete=True, exact_entities=len(worker['original_inventory']['entities']),
                          typed_identity_and_row_contracts_per_entity=3,
                          full_generated_business_workflows_qualified=False)
    except BaseException as error:
        record['error'] = type(error).__name__ + ': ' + str(error)
        raise
    finally:
        record['owned_directory_removed'] = owned is None or not owned.exists()
        save()


if __name__ == '__main__':
    main()
