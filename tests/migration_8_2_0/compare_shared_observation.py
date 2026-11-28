#!/usr/bin/env python3
"""Compare the complete public observation corpus against exact original observations."""
import argparse
import json
from pathlib import Path

from shared_observation_contract import (CORPUS, ContractError, digest, observe, same,
    strict_json, validate_corpus, validate_expected, compare_result, EXCEPTION)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    cases = validate_corpus(strict_json(CORPUS.read_text()))
    expected = validate_expected(strict_json(args.expected.read_text()), cases)
    executable = args.cpp.resolve()
    before = digest(executable)
    mismatches = []
    protocol = {}
    observations = {}
    exact = 0
    exceptions = 0
    for case in cases:
        actual, output = observe(executable, case)
        observations[case['name']] = actual
        protocol[case["name"]] = output
        match = compare_result(case, expected[case['name']], actual)
        exact += match == 'exact'
        exceptions += match == EXCEPTION
        if match is None:
            mismatches.append({"name": case["name"], "original": expected[case["name"]],
                               "candidate": actual})
    if digest(executable) != before:
        raise ContractError("The candidate executable changed during comparison")
    report = {"case_count": len(cases), "exact_matches": exact,
              "approved_exception_matches": exceptions, "exception": EXCEPTION,
              "accepted_cases": len(cases) - len(mismatches),
              "mismatches": mismatches, "candidate_sha256": before,
              "corpus_sha256": digest(CORPUS), "expected_sha256": digest(args.expected),
              "protocol_outputs": protocol, "candidate_observations": observations,
              "collector_sha256": digest(Path(__file__)), "whole_stage_complete": False}
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + "\n")
    print("Shared public observation decisions:", report["accepted_cases"], "/", len(cases),
          "accepted;", exact, "exact;", exceptions, "approved cleanup exceptions")
    return int(bool(mismatches))


if __name__ == "__main__":
    raise SystemExit(main())
