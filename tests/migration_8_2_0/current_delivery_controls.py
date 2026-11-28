"""Check service-package proofs and consumer admission in both Python modes."""
import copy
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import run_current_generated_consumer as consumer
import run_service_generated_workflow as adapter
import service_source_package_binding as binding
from run_generator_compiler import ROOT, BASE, load_worker


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def worker():
    job = load_worker()
    generation = BASE / 'm6_current_delivery_graph_library_generation.json'
    generated = BASE / 'm6_current_delivery_graph_library'
    oracle_path = BASE / 'm6_generated_graph_save_original_worker.json'
    proof_path = BASE / 'm6_current_delivery_graph_source_binding.json'
    baseline_path = BASE / 'm6_current_delivery_graph_service_native.json'
    parent, compiled, _ = binding.formal_inputs(generation, generated)
    oracle_bytes = oracle_path.read_bytes()
    oracle = job.strict_json(oracle_bytes)
    proof = job.strict_json(proof_path.read_bytes())
    binding.validate_bridge(proof, parent, compiled, oracle, oracle_bytes, generation.read_bytes())
    baseline = job.strict_json(baseline_path.read_bytes())
    consumer.validate_baseline(baseline, job.sha(generation.read_bytes()),
                               baseline['production_sha256'], baseline['source_sha256'])
    rejected = 0

    def rejects(call):
        nonlocal rejected
        try:
            call()
        except (ValueError, job.JobError):
            rejected += 1
        else:
            raise RuntimeError('An acceptance helper admitted a damaged input')

    for key, value in [
        ('schema', 'unknown'), ('complete', False), ('complete', 1),
        ('owned_directory_removed', False), ('semantic_result_normalization', True),
        ('whole_goal_complete', True), ('driver_sha256', '0' * 64),
        ('generation_sha256', '0' * 64), ('worker_sha256', '0' * 64),
        ('oracle_sha256', '0' * 64), ('model_sha256', compiled['model_sha256']),
        ('package_sha256', parent['model_sha256']), ('raw_input_name', 'foreign.xml'),
        ('package_entrance', '../models/main.xml'), ('source_changes', {}),
    ]:
        damaged = copy.deepcopy(proof)
        damaged[key] = value
        rejects(lambda: binding.validate_bridge(damaged, parent, compiled, oracle,
                                                 oracle_bytes, generation.read_bytes()))
    damaged = copy.deepcopy(proof)
    changed = next(iter(damaged['source_changes']))
    altered = damaged['source_changes'][changed]['after'].replace('pub struct', 'pub enum', 1)
    require(altered != damaged['source_changes'][changed]['after'], 'Use an actual implementation mutation')
    damaged['source_changes'][changed]['after'] = altered
    forged = copy.deepcopy(compiled)
    forged['original_sources_before'][changed] = forged['original_sources_after'][changed] = job.sha(altered.encode())
    rejects(lambda: binding.validate_bridge(damaged, parent, forged, oracle, oracle_bytes,
                                             generation.read_bytes()))
    for key, value in [('configuration', []), ('native_metadata', {}), ('scalar_types', [])]:
        forged = copy.deepcopy(compiled)
        forged[key] = value
        rejects(lambda: binding.validate_bridge(proof, parent, forged, oracle, oracle_bytes,
                                                 generation.read_bytes()))
    for key, value in [
        ('complete', False), ('complete', 1), ('owned_directory_removed', False),
        ('profile', 'sanitize'), ('generation_sha256', '0' * 64),
        ('production_sha256', {}), ('source_sha256', '0' * 64), ('steps', []),
    ]:
        damaged = copy.deepcopy(baseline)
        damaged[key] = value
        rejects(lambda: consumer.validate_baseline(damaged, job.sha(generation.read_bytes()),
            baseline['production_sha256'], baseline['source_sha256']))
    damaged = copy.deepcopy(baseline)
    damaged['steps'][0]['exit_code'] = False
    rejects(lambda: consumer.validate_baseline(damaged, job.sha(generation.read_bytes()),
        baseline['production_sha256'], baseline['source_sha256']))
    for path in ['bad;path', 'bad$path', 'bad"path', 'bad\\path', 'bad\npath']:
        rejects(lambda: consumer.quoted(path))
    require(consumer.quoted('/tmp/a b') == '"/tmp/a b"', 'Preserve literal spaces in CMake paths')
    require(consumer.canonical(True) != consumer.canonical(1)
        and consumer.canonical(1) != consumer.canonical(1.0)
        and consumer.canonical([1, 2]) != consumer.canonical([2, 1])
        and consumer.canonical({'a': 1, 'b': 2}) == consumer.canonical({'b': 2, 'a': 1}),
        'Full comparisons retain scalar types and array order')
    arguments = ['--generation', str(generation), '--generated', str(generated),
        '--receipt', 'unused.json', '--source', 'business.cpp', '--source-package-binding',
        str(proof_path), '--oracle', str(oracle_path), '--oracle-source', 'original.rs']
    parsed, remaining = adapter.parse_arguments(arguments)
    require(parsed.source_package_binding == proof_path
        and remaining == ['--source', 'business.cpp', '--oracle-source', 'original.rs'],
        'A partial parser must preserve exact workflow arguments')
    parsed, remaining = adapter.parse_arguments(arguments[:6] + ['--source-pack', 'unknown'])
    require(parsed.source_package_binding is None and remaining == ['--source-pack', 'unknown'],
            'Do not accept abbreviated source-package protocol arguments')
    optimize = ['-O'] if sys.flags.optimize else []
    with tempfile.TemporaryDirectory(prefix='teaql_delivery_controls_') as temporary:
        owned = Path(temporary)
        package_command = [sys.executable, *optimize, str(Path(binding.__file__)),
            '--generation', str(generation), '--generated', str(generated), '--oracle', str(oracle_path),
            '--receipt', str(proof_path), '--check']
        result = subprocess.run(package_command, capture_output=True, text=True)
        require(result.returncode == 0, result.stdout + result.stderr)
        bad = owned / 'proof.json'
        damaged = copy.deepcopy(proof)
        damaged['package_sha256'] = '0' * 64
        bad.write_text(json.dumps(damaged))
        broken = list(package_command)
        broken[broken.index('--receipt') + 1] = str(bad)
        result = subprocess.run(broken, capture_output=True, text=True)
        require(result.returncode != 0, 'CLI admitted a corrupted source package proof')
        rejected += 1
        command = [sys.executable, *optimize, str(Path(consumer.__file__)), '--generation', str(generation),
            '--generated', str(generated), '--baseline', str(baseline_path), '--namespace', 'cpp_graph_save',
            '--mode', 'modules', '--receipt', str(owned / 'unused.json'), '--validate-only',
            '--input', 'TEAQL_GENERATED_GRAPH_SAVE_CASES=' + str(ROOT / 'tests/parity/generated_graph_save_corpus_8_2_0.json')]
        result = subprocess.run(command, capture_output=True, text=True)
        require(result.returncode == 0, result.stdout + result.stderr)
        bad = owned / 'baseline.json'
        damaged = copy.deepcopy(baseline)
        damaged['complete'] = False
        bad.write_text(json.dumps(damaged))
        broken = list(command)
        broken[broken.index('--baseline') + 1] = str(bad)
        result = subprocess.run(broken, capture_output=True, text=True)
        require(result.returncode != 0, 'CLI admitted an incomplete native baseline')
        rejected += 1
        existing = owned / 'existing_console.json'
        existing.write_bytes(b'{"retained_evidence":true}\n')
        result = subprocess.run([sys.executable, *optimize,
            str(ROOT / 'tests/migration_8_2_0/run_current_console_workspace.py'),
            '--receipt', str(existing)], capture_output=True, text=True)
        require(result.returncode != 0 and existing.read_bytes() == b'{"retained_evidence":true}\n',
                'The console adapter must not rewrite preexisting evidence on argument failure')
        rejected += 1
    print(json.dumps(dict(complete=True, optimized=bool(sys.flags.optimize), rejected=rejected,
                         cli_and_imported=True, no_runtime_test_execution=True)))


def main():
    if sys.argv[1:] == ['--worker']:
        worker()
        return
    require(len(sys.argv) == 1, 'Unexpected control runner argument')
    environment = dict(os.environ)
    environment.pop('PYTHONOPTIMIZE', None)
    for optimize in [[], ['-O']]:
        subprocess.run([sys.executable, *optimize, str(Path(__file__).resolve()), '--worker'],
                       check=True, env=environment)


if __name__ == '__main__':
    main()
