"""Compare the current formal builtin SDK with its complete original SQLite run."""
import argparse
import json
import os
from pathlib import Path
import sys

from run_generator_compiler import ROOT, load_worker
from service_source_package_binding import formal_inputs, validate_bridge, require
from scalar_sqlite_oracle import CORPUS, RAW_CORPUS, observations, cpp_observations, canonical
import run_service_generated_workflow as workflow

CPP = ROOT / 'tests/parity/scalar_sqlite_8_2_0_probe.cpp'
RUST = ROOT / 'tests/parity/scalar_sqlite_admitted_8_2_0_original.rs'


def inputs(args):
    job = load_worker()
    require(not args.receipt.exists() and args.receipt.parent.is_dir(), 'Preserve preceding SQLite evidence')
    parent, worker, _ = formal_inputs(args.generation, args.generated)
    require(parent['generated_sources'] == job.file_manifest(args.generated), 'Preserve every emitted source byte')
    raw_oracle = args.oracle.read_bytes()
    oracle = job.strict_json(raw_oracle)
    binding = args.source_package_binding.read_bytes()
    validate_bridge(job.strict_json(binding), parent, worker, oracle, raw_oracle, args.generation.read_bytes())
    raw = observations(oracle, RUST.read_bytes())
    return raw, cpp_observations(raw), dict(
        oracle=str(args.oracle.resolve()), oracle_sha256=job.sha(raw_oracle),
        original_source_sha256=job.sha(RUST.read_bytes()),
        source_package_binding=str(args.source_package_binding.resolve()),
        source_package_binding_sha256=job.sha(binding),
        raw_model_sha256=parent['model_sha256'], package_sha256=worker['model_sha256'],
        native_spelling_adaptation='Only E root/getter/tryEval in the three minimal-read diagnostic strings',
        driver_source=Path(__file__).read_text(),
        oracle_validator_source=Path(__file__).with_name('scalar_sqlite_oracle.py').read_text(),
        semantic_result_normalization=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for name in ['generation', 'generated', 'oracle', 'source-package-binding', 'receipt']:
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--validate-only', action='store_true')
    args = parser.parse_args()
    raw, expected, binding = inputs(args)
    if args.validate_only:
        print('Verified 61 complete SQLite requests and the original API boundary; no C++ execution claimed')
        return
    previous_arguments, previous_input = sys.argv, os.environ.get('TEAQL_GENERATED_JSON_CASES')
    os.environ['TEAQL_GENERATED_JSON_CASES'] = str(CORPUS)
    sys.argv = [workflow.__file__, '--generation', str(args.generation), '--generated', str(args.generated),
        '--receipt', str(args.receipt), '--source', str(CPP), '--support-source', str(CORPUS),
        '--support-source', str(RAW_CORPUS), '--support-source', str(RUST),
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
            record.update(family='builtin_scalar_sqlite', scalar_sqlite_binding=binding,
                          original_expected=raw, expected=expected)
            executions = [step for step in record['steps'] if step['label'] == 'current_cpp_execute']
            if executions and executions[0]['exit_code'] == 0:
                record['actual'] = job.strict_json(executions[0]['stdout'])
            args.receipt.write_text(json.dumps(record, indent=2) + '\n')


if __name__ == '__main__':
    main()
