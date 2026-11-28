"""Apply the retained console acceptance procedure to the current qualified sources."""
import argparse
import json
from pathlib import Path

import run_console_workspace as console
import query_metadata_observer_sources as current
from run_generator_compiler import load_worker


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--receipt', type=Path, required=True)
    arguments, _ = parser.parse_known_args()
    receipt = arguments.receipt.resolve()
    job = load_worker()
    job.require(not receipt.exists() and receipt.parent.is_dir(), 'Preserve preceding console evidence')
    # Only source-version admission changes. Keep real builds, marker/edit
    # checks, package isolation, smoke assertions and cleanup in the old driver.
    previous = console.current_sources
    console.current_sources = current.current_sources
    try:
        console.main()
    finally:
        console.current_sources = previous
        if receipt.is_file():
            record = job.strict_json(receipt.read_bytes())
            record['current_source_admission'] = dict(
                adapter_source=Path(__file__).read_text(),
                adapter_sha256=job.sha(Path(__file__).read_bytes()),
                source_guard=current.__file__,
                source_guard_sha256=job.sha(Path(current.__file__).read_bytes()),
                source_candidate_sha256=current.ACTIVE_CANDIDATE_SHA256,
                acceptance_procedure_unchanged=True)
            receipt.write_text(json.dumps(record, indent=2) + '\n')


if __name__ == '__main__':
    main()
