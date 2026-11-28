"""Reject broader formatting exclusions while preserving the sealed prefix."""
import importlib.util
import json
from pathlib import Path
import sys

import query_metadata_observer_sources as gate
from run_generator_compiler import load_worker


def main():
    job = load_worker()
    job.require(not sys.argv[1:], 'Run all formatting source controls')
    spec = importlib.util.spec_from_file_location('imported_example_formatting', gate.__file__)
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    actual = (gate.ROOT / '.clang-format-ignore').read_bytes()
    predecessor = job.strict_json((gate.BASE / 'm7_examples_predecessor.json').read_bytes())
    row = predecessor['files']['.clang-format-ignore']
    before, checksum = row['source'].encode(), row['sha256']
    job.require(job.sha(before) == checksum, 'Preserve the exact formatting prefix')
    positives = rejected = 0
    for module in [gate, imported]:
        job.require(module.example_formatting_source(actual, checksum) == job.sha(actual),
                    'Admit the single exact current generated-library exclusion')
        positives += 1
        for invalid, previous in [
            (before, checksum),
            (actual + b'\n', checksum),
            (actual.replace(b'cpp_lib_core/lib/*', b'*'), checksum),
            (actual.replace(b'graph_save_console', b'other_example'), checksum),
            (actual.replace(b'teaql_core/', b'other_core/', 1), checksum),
            (actual, '0' * 64),
            (actual.decode(), checksum),
            (actual, True),
        ]:
            try:
                module.example_formatting_source(invalid, previous)
            except (ValueError, RuntimeError, TypeError):
                rejected += 1
            else:
                raise ValueError('An unqualified formatting exclusion was accepted')
    job.require(positives == 2 and rejected == 16, 'Run all direct/imported controls')
    print(json.dumps(dict(optimized=bool(sys.flags.optimize), positives=positives,
                         corruptions_rejected=rejected, runtime_changes=False)))


if __name__ == '__main__':
    main()
