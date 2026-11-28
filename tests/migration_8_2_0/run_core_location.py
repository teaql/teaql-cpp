"""Compile and execute header and named-module consumers without Runtime linkage."""
import argparse
import json
import os
from pathlib import Path
import shlex
import tempfile

from run_generator_compiler import load_worker
from module_factory_sources import ROOT, current_sources, require, digest


def main():
    job = load_worker()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--receipt', type=Path, required=True)
    args = parser.parse_args()
    receipt = args.receipt.resolve()
    require(not receipt.exists(), 'Preserve every earlier consumer receipt')
    source = Path(__file__).with_name('core_location_consumer.cpp').resolve()
    record = dict(schema='teaql.cpp.m6_core_location_consumers.v1', complete=False,
        production_sha256=current_sources(), source_sha256=digest(source.read_bytes()),
        driver_sha256=digest(Path(__file__).read_bytes()), profiles=[], whole_goal_complete=False)

    def save():
        receipt.write_text(json.dumps(record, indent=2) + '\n')

    save()
    for profile in ['native', 'modules_native']:
        build = ROOT / ('build_native_current' if profile == 'native' else 'build_modules_native')
        commands = job.strict_json((build / 'compile_commands.json').read_bytes())
        entry = next(row for row in commands if row['file'].endswith('/teaql_core/src/object_location.cpp'))
        command = shlex.split(entry['command'])
        index = command.index('-o')
        del command[index:index + 2]
        command = [part for part in command if part not in ['-c', entry['file']]]
        require(all('teaql_runtime' not in part and 'teaql_sql' not in part
                    and 'teaql_data_service' not in part for part in command),
                'The Core consumer must not see Runtime, SQL or DataService headers')
        libraries = [build / package / ('lib' + package + '.a')
                     for package in ['teaql_core', 'teaql_memory']]
        modules = []
        if profile == 'modules_native':
            for package in ['teaql_core', 'teaql_memory', 'teaql_async']:
                pcm = build / 'modules/CMakeFiles' / (package + '_module.dir') / (package + '.pcm')
                require(pcm.is_file(), 'Build the actual named module first')
                command.append('-fmodule-file=' + package + '=' + str(pcm))
                modules.append(pcm)
                libraries.append(build / 'modules' / ('lib' + package + '_module.a'))
            command.append('-DTEAQL_LOCATION_MODULE=1')
        require(all(path.is_file() for path in libraries), 'Build the Core/Memory archives first')
        result = dict(profile=profile, compile_template=entry,
            libraries={str(path): digest(path.read_bytes()) for path in libraries},
            modules={str(path): digest(path.read_bytes()) for path in modules}, steps=[])
        record['profiles'].append(result)
        save()
        with tempfile.TemporaryDirectory(prefix='teaql_core_location_consumer_') as temporary:
            owned = Path(temporary)
            executable = owned / 'consumer'
            for label, argv in [
                ('compile', [*command, str(source), '-Wl,--start-group', *map(str, libraries),
                             '-Wl,--end-group', '-lpthread', '-o', str(executable)]),
                ('execute', [str(executable)])]:
                completed = job.run_owned(argv, cwd=build, env=dict(os.environ), timeout=600)
                result['steps'].append(dict(label=label, command=argv,
                    exit_code=completed.returncode, stdout=completed.stdout, stderr=completed.stderr))
                save()
                require(completed.returncode == 0, 'Core-only consumer failed: ' + profile + '/' + label)
                if label == 'execute':
                    require(completed.stdout ==
                        'Core-only location ownership, wire naming and explicit copies passed\n',
                        'Require the entire Core-only workflow output')
            result.update(binary_sha256=digest(executable.read_bytes()),
                          binary_bytes_removed=executable.stat().st_size)
        require(not owned.exists(), 'Remove the exact owned compiler output after execution')
        result['owned_tree_removed'] = True
        save()
    require(current_sources() == record['production_sha256'], 'Production changed during consumer execution')
    record['complete'] = True
    save()
    print(json.dumps(dict(complete=True, profiles=[v['profile'] for v in record['profiles']],
        runtime_linkage=False, binary_bytes_removed=sum(v['binary_bytes_removed'] for v in record['profiles']))))


if __name__ == '__main__':
    main()
