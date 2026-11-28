#!/usr/bin/env python3
"""Compare actual standalone C++ logging against the complete original corpus."""
import argparse
import json
from pathlib import Path

from standalone_logging_contract import (CORPUS, ContractError, digest, observe, same,
    strict_json, validate_corpus, validate_expected)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    parser.add_argument("--corpus", type=Path, default=CORPUS)
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    cases = validate_corpus(strict_json(args.corpus.read_text()))
    expected = validate_expected(strict_json(args.expected.read_text()), cases)
    if args.report is not None and args.report.exists():
        raise ContractError("Inspect the existing standalone comparison before replacement")
    report = {"case_count": len(cases), "matches": [], "mismatches": [], "protocol_failures": [],
              "cpp_sha256": digest(args.cpp.resolve()), "expected_sha256": digest(args.expected),
              "whole_stage_complete": False}
    for case in cases:
        try:
            actual = observe(args.cpp, case)
        except ContractError as error:
            report["protocol_failures"].append({"name": case["name"], "error": str(error)})
            continue
        original = expected["observations"][case["name"]]
        if same(actual, original):
            report["matches"].append(case["name"])
        else:
            report["mismatches"].append({"name": case["name"], "original": original, "candidate": actual})
    report["exit_code"] = int(bool(report["mismatches"] or report["protocol_failures"]))
    if args.report is not None:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2, ensure_ascii=False)+"\n")
    print(json.dumps({"cases": len(cases), "matches": len(report["matches"]),
                      "mismatches": len(report["mismatches"]), "protocol_failures": len(report["protocol_failures"])}))
    return report["exit_code"]


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ContractError, OSError, ValueError) as error:
        raise SystemExit(str(error)) from error
