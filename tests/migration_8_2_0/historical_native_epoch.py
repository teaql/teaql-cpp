"""Admit retained native 5.0.6 checks from their complete original execution epoch."""

import argparse
import gzip
import hashlib
import json
from pathlib import Path
import re
import xml.etree.ElementTree as ET


ROOT = Path(__file__).resolve().parents[2]
TERMINAL = "docs/parity/current_full_native_after_receipt_repairs_terminal_5_0_6.json.gz"
TERMINAL_SHA256 = "069e8f05dee44c09f3c76b6a1471bc9cfdc4dddb56af166bb7ba7ed162d5c6c0"
SNAPSHOT = "docs/parity/current_full_native_after_receipt_repairs_inputs_5_0_6.json.gz"
SNAPSHOT_SHA256 = "f6b1c918896d58719991f69a539d304e2c988463a67b69b2057b70c49500fa5d"
REVIEW = "measurements/migration/2026_11_23_rust_8_2_0/m7_native_test_epoch_review.json"
REVIEW_SHA256 = "0c8174beb9538f242a0ed8f397cc10fd5ac421d03934e5ebe00479b8d28abcf7"
ROLES = {"historical_5_0_6_comparison", "historical_5_0_6_comparison_or_admission"}
REFERENCES = {"teaql-rs": "fe82a18982415f1746df9a2cf7c42f5e9abdc6d3",
              "teaql_code_gen": "45e1572c4956ca963410d8ea436ead3c8857087a"}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def strict_json(data):
    def unique(pairs):
        result = {}
        for key, value in pairs:
            require(key not in result, "Duplicate epoch JSON member: " + key)
            result[key] = value
        return result

    def invalid(value):
        raise ValueError("Non-finite epoch JSON value: " + value)

    return json.loads(data, object_pairs_hook=unique, parse_constant=invalid)


def checked_document(root, name, checksum):
    path = Path(root) / name
    require(path.is_file() and not path.is_symlink(), "Missing original epoch input: " + name)
    data = path.read_bytes()
    require(hashlib.sha256(data).hexdigest() == checksum,
            "Original epoch input changed: " + name)
    return strict_json(gzip.decompress(data) if path.suffix == ".gz" else data)


def qualified_epoch(root=ROOT):
    terminal = checked_document(root, TERMINAL, TERMINAL_SHA256)
    snapshot = checked_document(root, SNAPSHOT, SNAPSHOT_SHA256)
    review = checked_document(root, REVIEW, REVIEW_SHA256)
    require(terminal["complete"] is True and terminal["post_build_no_work"] is True
            and terminal["input_snapshot_sha256"] == SNAPSHOT_SHA256
            and type(terminal["input_changes"]) is dict and not terminal["input_changes"],
            "Require the complete unchanged original native epoch")
    for key, value in [("ctest_exit_code", 0), ("test_cases", 1103),
                       ("failures", 0), ("errors", 0), ("skips", 0)]:
        require(type(terminal[key]) is int and terminal[key] == value,
                "Original native execution did not complete: " + key)
    require(terminal["references_before"] == terminal["references_after"]
            == snapshot["references"] == REFERENCES,
            "Preserve both exact historical reference commits")
    for kind, count in [("native_artifacts", 708), ("native_libraries", 8)]:
        before, after = terminal[kind + "_before"], terminal[kind + "_after"]
        require(type(before) is dict and type(after) is dict and before == after
                and len(before) == count
                and all(type(value) is str and re.fullmatch("[0-9a-f]{64}", value)
                        for value in before.values()),
                "Original native artifact identities changed: " + kind)
    hashes = snapshot["hashes"]
    require(type(hashes) is dict and len(hashes) == 12151,
            "Preserve the complete original execution input snapshot")
    original_rows = terminal["registry"]["tests"]
    original = {row["name"]: row for row in original_rows}
    cases = list(ET.fromstring(terminal["junit"]).iter("testcase"))
    require(len(original_rows) == len(original) == len(cases) == 1103
            and len({case.get("name") for case in cases}) == 1103
            and {case.get("name") for case in cases} == set(original),
            "Original registry and complete JUnit coverage differ")
    require(all(case.get("status") == "run"
                and all(case.find(tag) is None for tag in ("failure", "error", "skipped"))
                for case in cases), "An original native check did not pass")
    require(review["complete_native_source_review"] is True
            and len(review["entries"]) == 1755
            and len({row["name"] for row in review["entries"]}) == 1755,
            "Require the complete source responsibility review")
    qualified = {}
    for row in review["entries"]:
        if row["responsibility"] not in ROLES:
            continue
        name = row["name"]
        require(name in original and re.fullmatch("[A-Za-z0-9_]+", name),
                "No original native execution for this historical responsibility")
        source_hashes = row.get("source_and_corpus_sha256", row.get("authority_source_sha256"))
        require(type(source_hashes) is dict and bool(source_hashes)
                and all(hashes.get("runtime:" + path) == checksum
                        for path, checksum in source_hashes.items()),
                "Historical source authority differs from the original execution: " + name)
        qualified[name] = original[name]
    require(len(qualified) == 289, "Keep exactly the reviewed remaining native responsibilities")
    return qualified


def admit(check_test=None, root=ROOT):
    qualified = qualified_epoch(root)
    require(check_test is None or check_test in qualified,
            "Only a reviewed original native check can use this historical receipt")
    return {"complete": True, "historical_baseline": REFERENCES["teaql-rs"],
            "original_complete_native_tests": 1103,
            "verified_historical_tests": 1 if check_test is not None else len(qualified),
            "selected_test": check_test, "current_cpp_runtime_executed": False,
            "current_imported_runtime_executed": False,
            "current_rust_8_2_0_acceptance_claimed": False, "whole_goal_complete": False}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--root", type=Path, default=ROOT)
    action = parser.add_mutually_exclusive_group()
    action.add_argument("--check-test")
    action.add_argument("--emit-cmake", action="store_true")
    args = parser.parse_args(argv)
    if args.emit_cmake:
        names = sorted(qualified_epoch(args.root))
        print("set(teaql_historical_epoch_native_tests\n    "
              + "\n    ".join(names) + "\n)")
    else:
        print(json.dumps(admit(args.check_test, args.root)))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
