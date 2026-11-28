"""Execute the real Runtime named-module result/diagnostic interfaces."""
import argparse
import json
import os
from pathlib import Path
import shlex
import tempfile

from run_generator_compiler import load_worker
from module_factory_sources import ROOT, current_sources, require, digest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--receipt', type=Path, required=True)
    args = parser.parse_args()
    receipt = args.receipt.resolve()
    require(not receipt.exists(), 'Preserve previous module evidence')
    job = load_worker()
    build = ROOT / 'build_modules_native'
    source = Path(__file__).with_name('expression_evaluation_module.cpp')
    entries = job.strict_json((build / 'compile_commands.json').read_bytes())
    entry = next(v for v in entries if v['file'].endswith('/teaql_runtime/src/lib.cppm')
                 and '-c ' in v['command'])
    command = shlex.split(entry['command'])
    index = command.index('-o')
    del command[index:index + 2]
    command = [v for v in command if v not in ['-c', entry['file']] and not v.startswith('@')]
    packages = ['teaql_runtime', 'teaql_sql', 'teaql_data_service', 'teaql_core', 'teaql_async', 'teaql_memory']
    libraries = [build / p / ('lib' + p + '.a') for p in packages if p != 'teaql_async']
    modules = []
    for p in packages:
        pcm = build / 'modules/CMakeFiles' / (p + '_module.dir') / (p + '.pcm')
        modules.append(pcm)
        command.append('-fmodule-file=' + p + '=' + str(pcm))
        libraries.append(build / 'modules' / ('lib' + p + '_module.a'))
    require(all(p.is_file() for p in [*libraries, *modules]), 'Build the actual Runtime module first')
    record = dict(schema='teaql.cpp.m6_expression_runtime_module.v1', complete=False,
        production_sha256=current_sources(), source_sha256=digest(source.read_bytes()),
        driver_sha256=digest(Path(__file__).read_bytes()),
        libraries_sha256={str(p): digest(p.read_bytes()) for p in libraries},
        modules_sha256={str(p): digest(p.read_bytes()) for p in modules}, steps=[], whole_goal_complete=False)

    def save():
        receipt.write_text(json.dumps(record, indent=2) + '\n')

    save()
    with tempfile.TemporaryDirectory(prefix='teaql_expression_runtime_module_') as temporary:
        owned = Path(temporary)
        executable = owned / 'consumer'
        for label, argv in [('compile', [*command, str(source), '-Wl,--start-group', *map(str, libraries),
            '-Wl,--end-group', '-lpthread', '-ldl', '-o', str(executable)]), ('execute', [str(executable)])]:
            result = job.run_owned(argv, cwd=build, env=dict(os.environ, TEAQL_LOG_ENDPOINT='off'), timeout=600)
            record['steps'].append(dict(label=label, command=argv, exit_code=result.returncode,
                stdout=result.stdout, stderr=result.stderr))
            save()
            require(result.returncode == 0, 'Imported runtime E failed: ' + label)
            if label == 'execute':
                require(result.stdout == 'Imported runtime E results and diagnostics retain Context boundaries\n',
                        'Require the complete imported workflow')
        record['binary_bytes_removed'] = executable.stat().st_size
    require(not owned.exists() and current_sources() == record['production_sha256'],
            'Require cleanup and unchanged production')
    record.update(complete=True, owned_tree_removed=True)
    save()
    print(json.dumps(dict(complete=True, binary_bytes_removed=record['binary_bytes_removed'])))


if __name__ == '__main__':
    main()
