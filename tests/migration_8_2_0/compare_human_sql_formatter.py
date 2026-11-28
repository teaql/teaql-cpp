#!/usr/bin/env python3
"""Compare current human SQL text with complete locked-source observations."""
import argparse
import json
from pathlib import Path

import human_sql_formatter_contract as c


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    parser.add_argument("--corpus", type=Path, default=c.CORPUS)
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    cases = c.validate_corpus(c.strict_json(args.corpus.read_text()))
    c.require(args.corpus.resolve() == c.CORPUS.resolve(), "Select the canonical human SQL corpus path")
    expected = c.validate_expected(c.strict_json(args.expected.read_text()), cases)
    if args.report:
        c.require(not args.report.exists(), "Preserve the existing formatter comparison")
    actual = c.observe(args.cpp, cases)
    differences = [{"name": case["name"], "expected": left, "actual": right}
                   for case, left, right in zip(cases, expected, actual) if not c.same(left, right)]
    report = {"runtime_commit": c.COMMIT, "case_count": len(cases), "matched": len(cases)-len(differences),
              "mismatches": differences, "binary_sha256": c.digest(args.cpp), "expected_sha256": c.digest(args.expected),
              "corpus_sha256": c.digest(c.CORPUS), "whole_stage_complete": False}
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, ensure_ascii=False, indent=2)+"\n")
    c.require(not differences, f"Human SQL formatter mismatch: {len(cases)-len(differences)}/{len(cases)} exact; "
              +", ".join(item["name"] for item in differences[:5]))
    print(f"Human SQL formatter: {len(cases)}/{len(cases)} exact observations; original inputs unchanged")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (c.ContractError, OSError, ValueError) as error:
        raise SystemExit("Human SQL formatter comparison rejected: "+str(error)) from error
