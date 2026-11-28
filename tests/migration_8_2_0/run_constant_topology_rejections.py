"""Observe graph validation through the separate original and C++ model entries."""
import argparse
import json
import os
from pathlib import Path
import shutil
import tempfile

from run_generator_compiler import ROOT, BASE, PRODUCER, REFERENCE, load_worker


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--receipt', type=Path, required=True)
    args = parser.parse_args()
    job = load_worker()
    receipt = args.receipt.resolve()
    job.require(not receipt.exists() and receipt.parent.is_dir(), 'Preserve prior graph-validation evidence')
    record = dict(schema='teaql.cpp.current_topology_graph_rejections.v1', complete=False,
        driver_source=Path(__file__).read_text(), steps=[], cases=[], whole_goal_complete=False)
    owned_path = None
    def save():
        receipt.write_text(json.dumps(record, indent=2) + '\n')
    def run(label, command, expected=0):
        result = job.run_owned(list(map(str, command)), cwd=ROOT, env=dict(os.environ), timeout=180)
        record['steps'].append(dict(label=label, command=list(map(str, command)),
            exit_code=result.returncode, stdout=result.stdout, stderr=result.stderr))
        save()
        if expected == 0:
            job.require(result.returncode == 0, 'Terminal bridge compilation failure: ' + label)
        else:
            job.require(result.returncode != 0 and 'com.skynet.codegenerator.meta.DomainGraphException:' in result.stderr,
                        'Require actual domain-graph validation, not a missing configuration or tool failure')
        return result
    try:
        record['free_bytes_before'] = shutil.disk_usage(ROOT).free
        with tempfile.TemporaryDirectory(prefix='teaql_topology_graph_validation_') as directory:
            owned = Path(directory)
            owned_path = owned
            record['owned_directory'] = directory
            java, javac = [str(Path(shutil.which(name)).resolve()) for name in ['java', 'javac']]
            classpaths = {}
            bridge_sources = [PRODUCER / 'tools/cpp_model_source/CppModelSource.java']
            for label, repository, bridge, prepared in [
                ('original', REFERENCE, 'cpp_reference_model_8_2_0/CppReferenceModel.java', 'original'),
                ('cpp', PRODUCER, 'cpp_compiled_model/CppCompiledModel.java', 'current')]:
                jars = (BASE / f'm6_{prepared}_generator_classpath.txt').read_text().strip().split(os.pathsep)
                paths = [repository / 'model/target/classes', repository / 'generator/target/classes',
                         *map(Path, [name for name in jars if '/io/teaql/codegen-core/' not in name])]
                job.require(all(path.exists() for path in paths), 'Require the complete separate prepared producer')
                classes = owned / (label + '_classes')
                classes.mkdir()
                source = PRODUCER / 'tools' / bridge
                run(label + '_bridge_compile', [javac, '-cp', os.pathsep.join(map(str, paths)),
                    '-d', classes, *bridge_sources, source])
                record[label + '_artifacts'] = {str(path): job.artifact_sha(path) for path in [Path(java), *paths]}
                record[label + '_bridge_sources'] = {str(path): job.sha(path.read_bytes()) for path in [*bridge_sources, source]}
                classpaths[label] = os.pathsep.join(map(str, [classes, *paths]))
            worker = job.strict_json((BASE / 'm6_constant_topology_ordered_original_worker.json').read_bytes())
            parent = job.strict_json((BASE / 'm6_constant_topology_ordered_original.json').read_bytes())
            configuration = owned / 'configuration.json'
            configuration.write_text(json.dumps(worker['resolution_document']))
            toolchain = owned / 'toolchain.json'
            toolchain.write_text(json.dumps(parent['toolchain']))
            for kind in ['cycle_pair', 'cycle_three', 'depth_exceeded']:
                model = ROOT / f'tests/migration_8_2_0/models/constant_topology/{kind}.xml'
                results = {}
                for label in ['original', 'cpp']:
                    output = owned / (kind + '_' + label)
                    if label == 'original':
                        command = [java, '-cp', classpaths[label], 'CppReferenceModel', model, output,
                                   owned / (kind + '_inventory.json')]
                    else:
                        command = [java, '-cp', classpaths[label], 'CppCompiledModel', model, output,
                                   '--rust-configuration=' + str(configuration), '--rust-toolchain-lock=' + str(toolchain)]
                    result = run(kind + '_' + label, command, expected=1)
                    results[label] = result.stderr.split('com.skynet.codegenerator.meta.DomainGraphException:', 1)[1].split('\n\tat ', 1)[0].strip()
                    job.require(not output.exists(), 'An invalid topology must not publish generated files')
                job.require(results['original'] == results['cpp'], 'Keep the complete original graph failure message')
                record['cases'].append(dict(kind=kind, model=str(model), model_sha256=job.sha(model.read_bytes()),
                    original=results['original'], cpp=results['cpp'], generated_sources_published=False))
            record['complete'] = True
    except BaseException as error:
        record['error'] = type(error).__name__ + ': ' + str(error)
        raise
    finally:
        record['owned_directory_removed'] = owned_path is None or not owned_path.exists()
        record['free_bytes_after'] = shutil.disk_usage(ROOT).free
        save()


if __name__ == '__main__':
    main()
