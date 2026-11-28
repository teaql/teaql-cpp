#!/usr/bin/env python3
"""Retain all public routing mismatches while accounting for the excluded SDK notice."""
import argparse
import json
from pathlib import Path

from compare_runtime_logging_context import observation_match
from runtime_logging_routing_contract import HERE, ContractError, checked_json, corpus_inputs, observe, validate_expected


def compare(cpp, expected_path, corpus_path):
    corpus = corpus_inputs(corpus_path)
    expected = validate_expected(checked_json(expected_path.read_text()), corpus, corpus_path)
    mismatches, boundaries = [], []
    for case in corpus["cases"]:
        actual = observe(cpp, case)
        original = expected["observations"][case["name"]]
        match = observation_match(actual, original)
        if match is None:
            mismatches.append({"name": case["name"], "original": original, "candidate": actual})
        elif match != "exact":
            boundaries.append({"name": case["name"], "boundary": match})
    return corpus, mismatches, boundaries


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    parser.add_argument("--corpus", type=Path, default=HERE / "runtime_logging_routing_corpus.json")
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    corpus, mismatches, boundaries = compare(args.cpp.resolve(), args.expected, args.corpus)
    matched = len(corpus["cases"]) - len(mismatches)
    report = {"case_count": len(corpus["cases"]), "matched": matched,
              "exact_matches": matched - len(boundaries), "scope_boundaries": boundaries,
              "mismatches": mismatches, "whole_stage_complete": False}
    if args.report:
        args.report.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n")
    print(f"Public routing observations: {matched}/{len(corpus['cases'])}")
    if mismatches:
        print("Mismatches: " + ", ".join(item["name"] for item in mismatches))
    return int(bool(mismatches))


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ContractError, OSError, ValueError) as error:
        raise SystemExit(str(error)) from error
