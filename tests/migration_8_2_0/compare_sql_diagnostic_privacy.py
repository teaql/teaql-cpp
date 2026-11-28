#!/usr/bin/env python3
"""Compare the complete SQL diagnostic privacy corpus against exact original observations."""
import argparse
import json
from pathlib import Path

from sql_diagnostic_privacy_contract import (CORPUS, ContractError, digest, observe, same,
    strict_json, validate_corpus, validate_expected)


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
    for case in cases:
        actual, output = observe(executable, case)
        protocol[case["name"]] = output
        if not same(actual, expected[case["name"]]):
            mismatches.append({"name": case["name"], "original": expected[case["name"]],
                               "candidate": actual})
    if digest(executable) != before:
        raise ContractError("The candidate executable changed during comparison")
    report = {"case_count": len(cases), "matched": len(cases) - len(mismatches),
              "mismatches": mismatches, "candidate_sha256": before,
              "corpus_sha256": digest(CORPUS), "expected_sha256": digest(args.expected),
              "protocol_outputs": protocol, "whole_stage_complete": False}
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + "\n")
    print("Shared SQL diagnostic privacy observations:", report["matched"], "/", len(cases))
    return int(bool(mismatches))


if __name__ == "__main__":
    raise SystemExit(main())
