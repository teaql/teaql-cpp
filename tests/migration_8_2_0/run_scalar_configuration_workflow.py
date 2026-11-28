"""Execute the builtin scalar continuation without changing historical workflow gates."""
import argparse
import json
import os
from pathlib import Path
import sys

from run_generator_compiler import ROOT, load_worker
from service_source_package_binding import formal_inputs, validate_bridge, require
import run_service_generated_workflow as workflow
from scalar_configuration_oracle import CORPUS, observations, cpp_observations, canonical, NATIVE_METHODS
from scalar_configuration_oracle import reads_observations, cpp_reads_observations

CPP = ROOT / 'tests/parity/scalar_configuration_8_2_0_probe.cpp'
RUST = ROOT / 'tests/parity/scalar_configuration_8_2_0_original.rs'


def inputs(args):
    job = load_worker()
    require(not args.receipt.exists() and args.receipt.parent.is_dir(), 'Preserve previous scalar evidence')
    parent, worker, _ = formal_inputs(args.generation, args.generated)
    require(parent['generated_sources'] == job.file_manifest(args.generated),
            'Keep every actual published C++ source byte, including validation-only runs')
    oracle_bytes = args.oracle.read_bytes()
    oracle = job.strict_json(oracle_bytes)
    binding_bytes = args.source_package_binding.read_bytes()
    validate_bridge(job.strict_json(binding_bytes), parent, worker, oracle,
                    oracle_bytes, args.generation.read_bytes())
    reads = getattr(args, 'reads', False)
    original_source = RUST.with_name('scalar_configuration_reads_8_2_0_original.rs') if reads else RUST
    raw = (reads_observations if reads else observations)(oracle, original_source.read_bytes())
    expected = (cpp_reads_observations if reads else cpp_observations)(raw)
    if args.metadata:
        raw = dict(configuration=worker['configuration'], native_metadata=worker['native_metadata'])
        expected = raw
    return raw, expected, dict(
        oracle=str(args.oracle.resolve()), oracle_sha256=job.sha(oracle_bytes),
        original_source_sha256=job.sha(original_source.read_bytes()),
        original_observation_sha256=job.sha(canonical(raw).encode()),
        source_package_binding=str(args.source_package_binding.resolve()),
        source_package_binding_sha256=job.sha(binding_bytes),
        raw_model_sha256=parent['model_sha256'], package_sha256=worker['model_sha256'],
        native_method_spellings=('E root, selected getter and tryEval in the three diagnostic strings only'
                                 if reads else {} if args.metadata else NATIVE_METHODS),
        driver_source=Path(__file__).read_text(),
        oracle_validator_source=Path(__file__).with_name('scalar_configuration_oracle.py').read_text(),
        semantic_result_normalization=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for name in ['generation', 'generated', 'oracle', 'source-package-binding', 'receipt']:
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--validate-only', action='store_true')
    family = parser.add_mutually_exclusive_group()
    family.add_argument('--metadata', action='store_true')
    family.add_argument('--reads', action='store_true')
    args = parser.parse_args()
    raw, expected, binding = inputs(args)
    if args.validate_only:
        print('Verified complete scalar inputs and original binding; no C++ execution claimed')
        return
    previous_arguments = sys.argv
    previous_input = os.environ.get('TEAQL_GENERATED_JSON_CASES')
    os.environ['TEAQL_GENERATED_JSON_CASES'] = str(CORPUS)
    # The retained gate's exact-output mode is stricter than JSON equality.
    # This adapter validates and records the original result and its sole
    # language-native spelling adaptation before invoking that unchanged gate.
    source = (CPP.with_name('scalar_configuration_reads_8_2_0_probe.cpp') if args.reads else
              CPP.with_name('scalar_configuration_metadata_8_2_0_probe.cpp') if args.metadata else CPP)
    original_source = RUST.with_name('scalar_configuration_reads_8_2_0_original.rs') if args.reads else RUST
    sys.argv = [workflow.__file__, '--generation', str(args.generation),
        '--generated', str(args.generated), '--receipt', str(args.receipt),
        '--source', str(source), '--support-source', str(CORPUS), '--support-source', str(original_source),
        *(['--support-source', str(ROOT / 'tests/support/generated_metadata_8_2_0_observer.hpp')]
          if args.metadata else []),
        '--expected', canonical(expected), '--current-layout']
    try:
        workflow.main()
    finally:
        sys.argv = previous_arguments
        if previous_input is None:
            os.environ.pop('TEAQL_GENERATED_JSON_CASES', None)
        else:
            os.environ['TEAQL_GENERATED_JSON_CASES'] = previous_input
        if args.receipt.is_file():
            job = load_worker()
            record = job.strict_json(args.receipt.read_bytes())
            record['family'] = ('builtin_scalar_configuration_reads' if args.reads else
                                'builtin_scalar_configuration_metadata' if args.metadata else
                                'builtin_scalar_configuration')
            record['scalar_configuration_binding'] = binding
            record['original_expected'] = raw
            record['expected'] = expected
            executions = [step for step in record['steps'] if step['label'] == 'current_cpp_execute']
            if executions and executions[0]['exit_code'] == 0:
                record['actual'] = job.strict_json(executions[0]['stdout'])
            args.receipt.write_text(json.dumps(record, indent=2) + '\n')


if __name__ == '__main__':
    main()
