"""Retain complete current diagnostics after a successful current build."""
import argparse
import gzip
import json
from pathlib import Path

import runtime_state_debug_contract as c


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--profile", choices=["native", "sanitize"], required=True)
    args = parser.parse_args()
    observations_path = args.output.with_suffix(".json.gz")
    report_path = args.output.with_suffix(".json")
    c.require(not observations_path.exists() and not report_path.exists(), "Completed observations are immutable")
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    expected = c.read_expected(args.expected, cases)
    actual = c.observe(args.cpp, cases)
    c.compare(expected, actual)
    observations_path.write_bytes(gzip.compress((json.dumps(actual) + "\n").encode(), mtime=0))
    sources = ["teaql_core/include/teaql/core/entity.hpp", "teaql_core/include/teaql/core/entity_debug.hpp",
               "teaql_runtime/include/teaql/runtime/expression_binding.hpp",
               "teaql_runtime/include/teaql/runtime/entity_runtime.hpp", "teaql_runtime/src/entity_runtime.cpp",
               "teaql_runtime/src/entity_key.cpp", "tests/parity/runtime_state_debug_8_2_0_probe.cpp",
               "teaql_runtime/tests/loaded_snapshot_cache_8_2_0_tests.cpp",
               "tests/migration_8_2_0/runtime_state_debug_contract.py", str(Path(__file__).relative_to(c.ROOT))]
    report = {"schema": "teaql.cpp.runtime_state_debug_candidate.v1", "profile": args.profile,
              "matched_observations": len(actual), "binary": str(args.cpp), "binary_sha256": c.digest(args.cpp),
              "corpus_sha256": c.digest(c.CORPUS), "expected": str(args.expected),
              "expected_sha256": c.digest(args.expected), "observations": str(observations_path),
              "observations_sha256": c.digest(observations_path),
              "source_sha256": {name: c.digest(c.ROOT / name) for name in sources}}
    report_path.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({"profile": args.profile, "matched_observations": len(actual)}))


if __name__ == "__main__":
    main()
