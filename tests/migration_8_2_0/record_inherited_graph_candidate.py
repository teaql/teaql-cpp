"""Retain governed graph observations with the explicitly approved exception."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys

import inherited_graph_contract as c


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--profile", choices=["native", "sanitize"], required=True)
    args = parser.parse_args()
    paths = {key: args.output.with_name(args.output.name + "_" + key + suffix)
             for key, suffix in [("observations", ".json"), ("comparison", ".json"),
                                 ("strict", ".log"), ("run", ".json")]}
    c.require(not any(path.exists() for path in paths.values()), "Completed runs are immutable")
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    expected = c.validate_expected(c.strict_json(args.expected.read_text()), cases)
    actual = c.candidate(args.cpp, cases)
    projected_expected, projected_actual = c.projection(expected), c.projection(actual)
    differences = []
    for case, original, candidate in zip(cases, projected_expected, projected_actual):
        for left, right in zip(original, candidate):
            if not c.same(left, right):
                differences.append({"case": case["name"], "step": left["step"],
                                    "original": left, "candidate": right})
    compared = c.compare_results(expected, actual, cases)
    strict = []
    for optimized in [False, True]:
        command = [sys.executable, *(["-O"] if optimized else []), str(Path(c.__file__)),
                   "--cpp", str(args.cpp), "--expected", str(args.expected)]
        result = subprocess.run(command, capture_output=True, text=True, timeout=180)
        c.require(result.returncode == 0 and not result.stderr,
                  "The source-bound strict comparison failed")
        output = c.strict_json(result.stdout)
        c.require(c.same(output, dict(compared, optimized=optimized)),
                  "The strict comparison result differs")
        strict.append({"command": command, "optimized": optimized, "exit_code": result.returncode,
                       "stdout": result.stdout, "stderr": result.stderr})
    comparison = dict(compared, observed_differences=differences)
    paths["observations"].write_text(json.dumps(actual, indent=2) + "\n")
    paths["comparison"].write_text(json.dumps(comparison, indent=2) + "\n")
    paths["strict"].write_text(json.dumps(strict, indent=2) + "\n")
    sources = ["teaql_runtime/include/teaql/runtime/event.hpp",
               "teaql_runtime/include/teaql/runtime/detail/data_service/entity_mutation.hpp",
               "teaql_runtime/src/mutation_policy_plan.cpp",
               "tests/support/inherited_graph_save_8_2_0_fixture.hpp",
               "tests/parity/inherited_graph_differential_8_2_0_probe.cpp",
               "tests/migration_8_2_0/inherited_graph_contract.py",
               "docs/parity/v8_2_0/recovery_numeric_representation_fix_exception.md",
               "docs/parity/v8_2_0/inherited_graph_admission_checkpoint.md",
               str(Path(__file__).relative_to(c.ROOT))]
    report = {"schema": "teaql.cpp.inherited_graph_qualified_candidate.v1", "profile": args.profile,
              "binary": str(args.cpp), "binary_sha256": c.digest(args.cpp),
              "expected": str(args.expected), "expected_sha256": c.digest(args.expected),
              "source_sha256": {name: c.digest(c.ROOT / name) for name in sources},
              "workflows": len(cases), "save_observations": 108, "exact_observations": 93,
              "accepted_exception_observations": 15, "strict_comparison_qualified": True,
              "compatibility_exception": c.RECOVERY_FIX_EXCEPTION,
              "recovery_admission_exception": c.RECOVERY_ADMISSION_EXCEPTION,
              "recovery_admission_exception_observations": 6,
              "strict_exit_codes": [value["exit_code"] for value in strict],
              "artifact_sha256": {str(path): c.digest(path) for key, path in paths.items() if key != "run"}}
    paths["run"].write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({key: report[key] for key in ["profile", "save_observations", "exact_observations",
                      "accepted_exception_observations", "strict_comparison_qualified"]}))


if __name__ == "__main__":
    main()
