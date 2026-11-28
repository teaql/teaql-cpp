#!/usr/bin/env python3
"""Compare public Context construction with retained, exact-source Rust evidence."""
import argparse
import copy
import json
from pathlib import Path

from runtime_logging_context_contract import HERE, ContractError, checked_json, corpus_inputs, equivalent, observe, validate_expected

TELEMETRY_NOTICE = (
    "TeaQL telemetry: supported, disabled. Enable full masked diagnostics with "
    "TEAQL_TELEMETRY_ENABLED=true TEAQL_TELEMETRY_SERVICE_NAME=<application-name> "
    "TEAQL_TELEMETRY_OTLP_ENDPOINT=<collector-url>\n"
)
TELEMETRY_BOUNDARY = "OUT_OF_SCOPE_STANDARD_TELEMETRY_STARTUP_NOTICE_8_2_0"


def observation_match(actual, original):
    if equivalent(actual, original):
        return "exact"
    # Retain raw evidence. Only this complete, once-per-process notice belongs
    # to the excluded Rust standard telemetry adapter. All other bytes and all
    # Context action outcomes, startup records and files remain observable.
    lines = original["stderr"].split("\n")
    if lines.count(TELEMETRY_NOTICE[:-1]) != 1:
        return None
    scoped = copy.deepcopy(original)
    lines.remove(TELEMETRY_NOTICE[:-1])
    scoped["stderr"] = "\n".join(lines)
    return TELEMETRY_BOUNDARY if equivalent(actual, scoped) else None


def compare(cpp, expected_path, corpus_path):
    corpus = corpus_inputs(corpus_path)
    expected = validate_expected(checked_json(expected_path.read_text()), corpus, corpus_path)
    mismatches = []
    boundaries = []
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
    parser.add_argument("--corpus", type=Path, default=HERE / "runtime_logging_context_corpus.json")
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    corpus, mismatches, boundaries = compare(args.cpp.resolve(), args.expected, args.corpus)
    matched = len(corpus["cases"]) - len(mismatches)
    report = {"case_count": len(corpus["cases"]), "matched": matched,
              "exact_matches": matched - len(boundaries), "scope_boundaries": boundaries,
              "mismatches": mismatches, "whole_stage_complete": False}
    if args.report:
        args.report.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n")
    print(f"UserContext logging observations: {report['matched']}/{report['case_count']}")
    if mismatches:
        print("Mismatches: " + ", ".join(item["name"] for item in mismatches))
    return int(bool(mismatches))


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ContractError, OSError, ValueError) as error:
        raise SystemExit(str(error)) from error
