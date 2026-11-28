"""Execute the complete renamed public Business-ID model against its fresh original."""
import argparse
import json
import os
from pathlib import Path
import sys

from run_generator_compiler import ROOT, load_worker
from service_source_package_binding import formal_inputs, validate_bridge, require
from business_id_delivery_oracle import CORPUS, ORIGINAL, PUBLIC_TEST_KEY, observations, canonical
import run_service_generated_workflow as workflow

CPP = ROOT / 'tests/migration_8_2_0/consumers/business_id_delivery.cpp'
RUST = ROOT / 'tests/parity/generated_business_id_delivery_8_2_0_original.rs'


def inputs(args):
    job = load_worker()
    require(not args.receipt.exists() and args.receipt.parent.is_dir(), 'Preserve preceding Business-ID evidence')
    parent, worker, _ = formal_inputs(args.generation, args.generated)
    require(parent['generated_sources'] == job.file_manifest(args.generated), 'Preserve the actual emitted SDK')
    oracle_bytes = ORIGINAL.read_bytes()
    oracle = job.strict_json(oracle_bytes)
    proof_bytes = args.source_package_binding.read_bytes()
    validate_bridge(job.strict_json(proof_bytes), parent, worker, oracle,
                    oracle_bytes, args.generation.read_bytes())
    values = observations(oracle, RUST.read_bytes())
    return values, dict(original=str(ORIGINAL), original_sha256=job.sha(oracle_bytes),
        original_source_sha256=job.sha(RUST.read_bytes()),
        source_package_binding_sha256=job.sha(proof_bytes),
        public_fixture_environment={'TEAQL_BUSINESS_ID_KEY_V1_HEX': PUBLIC_TEST_KEY},
        public_test_material=True, semantic_result_normalization=False,
        driver_source=Path(__file__).read_text(),
        oracle_validator_source=Path(__file__).with_name('business_id_delivery_oracle.py').read_text())


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for name in ['generation', 'generated', 'source-package-binding', 'receipt']:
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--validate-only', action='store_true')
    args = parser.parse_args()
    expected, binding = inputs(args)
    if args.validate_only:
        print('Verified all sixteen public-model Business-ID records; no C++ execution claimed')
        return
    environment = {'TEAQL_GENERATED_BUSINESS_ID_CASES': str(CORPUS),
                   'TEAQL_BUSINESS_ID_KEY_V1_HEX': PUBLIC_TEST_KEY}
    previous_environment = {key: os.environ.get(key) for key in environment}
    previous_arguments = sys.argv
    os.environ.update(environment)
    sys.argv = [workflow.__file__, '--generation', str(args.generation), '--generated', str(args.generated),
        '--receipt', str(args.receipt), '--source', str(CPP), '--support-source', str(CORPUS),
        '--support-source', str(RUST), '--expected', canonical(expected), '--current-layout']
    try:
        workflow.main()
    finally:
        sys.argv = previous_arguments
        for key, value in previous_environment.items():
            if value is None:
                os.environ.pop(key, None)
            else:
                os.environ[key] = value
        if args.receipt.is_file():
            job = load_worker()
            record = job.strict_json(args.receipt.read_bytes())
            record.update(family='business_id_public_delivery', original_expected=expected,
                          expected=expected, business_id_delivery_binding=binding)
            results = [step for step in record['steps'] if step['label'] == 'current_cpp_execute']
            if results and results[0]['exit_code'] == 0:
                record['actual'] = job.strict_json(results[0]['stdout'])
            args.receipt.write_text(json.dumps(record, indent=2) + '\n')


if __name__ == '__main__':
    main()
