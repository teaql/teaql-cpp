#!/usr/bin/env python3
"""Replay all original public RuntimeLogger observations against C++."""
import argparse
import json
from pathlib import Path

from runtime_logging_contract import HERE, ContractError, checked_json, corpus_inputs, equivalent, observe, validate_expected


def compare(cpp, expected_path, corpus_path=HERE / "runtime_logging_corpus.json"):
    corpus = corpus_inputs(corpus_path)
    expected = validate_expected(checked_json(expected_path.read_text()), corpus, corpus_path)
    mismatches = []
    for case in corpus["cases"]:
        actual = observe(cpp, case)
        if not equivalent(actual, expected["observations"][case["name"]]):
            mismatches.append({"name": case["name"], "original": expected["observations"][case["name"]], "candidate": actual})
    return corpus, mismatches


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    parser.add_argument("--corpus", type=Path, default=HERE / "runtime_logging_corpus.json")
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    corpus, mismatches = compare(args.cpp.resolve(), args.expected, args.corpus)
    report = {"case_count": len(corpus["cases"]), "matched": len(corpus["cases"]) - len(mismatches), "mismatches": mismatches}
    if args.report:
        args.report.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n")
    print(f"RuntimeLogger public observations: {report['matched']}/{report['case_count']}")
    if mismatches:
        print("Mismatches: " + ", ".join(item["name"] for item in mismatches))
    return int(bool(mismatches))


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ContractError, OSError, ValueError) as error:
        raise SystemExit(str(error)) from error
