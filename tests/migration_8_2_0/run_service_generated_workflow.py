"""Run the existing workflow gate with an explicitly proved service-package pair.

The historical XML gate stays unchanged. Its oracle receives the retained
original reference; the independent package proof binds that reference to the
fresh formal artifact. No worker identity or observed result is rewritten.
"""
import argparse
import json
from pathlib import Path
import sys

import run_generated_workflow as workflow
from run_generator_compiler import load_worker
from service_source_package_binding import formal_inputs, require, validate_bridge


def parse_arguments(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for name in ['generation', 'generated', 'receipt']:
        parser.add_argument('--' + name, type=Path, required=True)
    for name in ['oracle', 'source-package-binding']:
        parser.add_argument('--' + name, type=Path)
    return parser.parse_known_args(arguments)


def main():
    args, remaining = parse_arguments()
    job = load_worker()
    parent, worker, _ = formal_inputs(args.generation, args.generated)
    require(bool(args.oracle) == bool(args.source_package_binding),
            'An original semantic oracle requires its independent package proof')
    oracle_bytes = args.oracle.read_bytes() if args.oracle else None
    oracle = job.strict_json(oracle_bytes) if oracle_bytes is not None else worker
    binding_bytes = args.source_package_binding.read_bytes() if args.source_package_binding else None
    if binding_bytes is not None:
        validate_bridge(job.strict_json(binding_bytes), parent, worker, oracle,
                        oracle_bytes, args.generation.read_bytes())
    require(not args.receipt.exists(), 'Preserve preceding workflow evidence')

    def qualified_reference(generation, current):
        require(generation == args.generation.resolve() and current == parent,
                'Use only the exact package whose independent source proof was checked')
        return oracle

    previous_arguments = sys.argv
    previous_reference = workflow.generation_reference
    sys.argv = [workflow.__file__, '--generation', str(args.generation), '--generated', str(args.generated),
                *(['--oracle', str(args.oracle)] if args.oracle else []), '--receipt', str(args.receipt),
                *remaining]
    workflow.generation_reference = qualified_reference
    try:
        workflow.main()
    finally:
        workflow.generation_reference = previous_reference
        sys.argv = previous_arguments
        if args.receipt.is_file():
            record = job.strict_json(args.receipt.read_bytes())
            record['formal_service_binding'] = dict(
                adapter_source=Path(__file__).read_text(),
                adapter_sha256=job.sha(Path(__file__).read_bytes()),
                proof=str(args.source_package_binding.resolve()) if args.source_package_binding else None,
                proof_sha256=job.sha(binding_bytes) if binding_bytes is not None else None,
                raw_model_sha256=parent['model_sha256'], package_sha256=worker['model_sha256'],
                oracle_sha256=job.sha(oracle_bytes) if oracle_bytes is not None else None,
                original_result_rewritten=False)
            args.receipt.write_text(json.dumps(record, indent=2) + '\n')


if __name__ == '__main__':
    main()
