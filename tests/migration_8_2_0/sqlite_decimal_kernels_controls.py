#!/usr/bin/env python3
"""Corruption and CLI controls for exact Decimal evidence, including imports."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import sqlite_decimal_kernels_contract as c


def rejected(function, value, *arguments):
    try:
        function(value, *arguments)
    except c.ContractError:
        return
    raise c.ContractError("Corrupted Decimal evidence was accepted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=Path, required=True)
    parser.add_argument("--cpp", type=Path, required=True)
    args = parser.parse_args()
    corpus = c.strict_json(c.CORPUS.read_text())
    cases = c.validate_corpus(corpus)
    record = c.strict_json(args.expected.read_text())
    c.validate_expected(record, cases)
    count = 0
    for change in [lambda value: value.update(schema="bad"),
                   lambda value: value.update(runtime_commit="0" * 40),
                   lambda value: value["cases"].pop(),
                   lambda value: value["cases"].reverse(),
                   lambda value: value["cases"][0].update(sql="SELECT 1"),
                   lambda value: value["cases"][0].update(setup=["DROP TABLE amounts"]),
                   lambda value: value["cases"].append(copy.deepcopy(value["cases"][0]))]:
        broken = copy.deepcopy(corpus)
        change(broken)
        rejected(c.validate_corpus, broken)
        count += 1
    for change in [lambda value: value.update(schema="bad"),
                   lambda value: value.update(runtime_commit="0" * 40),
                   lambda value: value.update(corpus_sha256="0" * 64),
                   lambda value: value.update(fixture_sha256="0" * 64),
                   lambda value: value["source_sha256"].clear(),
                   lambda value: value["source_sha256"].update({c.SOURCES[0]: "0" * 64}),
                   lambda value: value["observations"].pop(),
                   lambda value: value["observations"].reverse(),
                   lambda value: value["observations"][0].update(name="bad"),
                   lambda value: value["observations"][0].update(rows={})]:
        broken = copy.deepcopy(record)
        change(broken)
        rejected(c.validate_expected, broken, cases)
        count += 1
    def index(kind):
        return next(i for i, item in enumerate(record["observations"])
                    if item.get("rows") and item["rows"][0][0].get("kind") == kind)
    text = index("text")
    integer = index("integer")
    error = next(i for i, item in enumerate(record["observations"]) if "error" in item)
    for item_index, key, values in [(text, "value", [True, 1, None, "KERNEL_PRIVATE_CANARY"]),
                                    (integer, "value", [1, "-0", "9223372036854775808"]),
                                    (error, "code", [True, 0]),
                                    (error, "error", ["", "KERNEL_PRIVATE_CANARY"])]:
        for value in values:
            broken = copy.deepcopy(record)
            target = broken["observations"][item_index]
            if item_index != error:
                target = target["rows"][0][0]
            target[key] = value
            rejected(c.validate_expected, broken, cases)
            count += 1
    for invalid in ['{"a":1,"a":2}', '{"a":NaN}', '{"a":Infinity}']:
        rejected(c.strict_json, invalid)
        count += 1
    comparator = Path(__file__).with_name("compare_sqlite_decimal_kernels.py")
    flags = ["-O"] if sys.flags.optimize else []
    with tempfile.TemporaryDirectory(prefix="teaql_decimal_controls_") as directory:
        owned = Path(directory)
        marker = owned / "executed"
        fake = owned / "observer"
        fake.write_text("#!" + sys.executable + "\nfrom pathlib import Path\nPath(" + repr(str(marker)) + ").touch()\n")
        fake.chmod(0o700)
        bad = owned / "bad.json"
        bad.write_text("{}\n")
        for arguments in [[], ["--cpp", str(fake)], ["--cpp", str(fake), "--expected", str(bad)]]:
            step = subprocess.run([sys.executable, *flags, str(comparator), *arguments], text=True, capture_output=True)
            c.require(step.returncode != 0 and not marker.exists(), "Invalid CLI/evidence executed an observer")
        broken = copy.deepcopy(record)
        broken["observations"][text]["rows"][0][0]["value"] = "123.45"
        c.require(not c.same(broken, record), "The decimal corruption must change the result")
        c.validate_expected(broken, cases)
        bad.write_text(json.dumps(broken))
        step = subprocess.run([sys.executable, *flags, str(comparator), "--cpp", str(args.cpp.resolve()),
                               "--expected", str(bad)], text=True, capture_output=True)
        c.require(step.returncode != 0 and "mismatches" in step.stderr,
                  "Actual comparison accepted a changed exact decimal result")
    print(json.dumps({"imported_corruptions_rejected": count, "cli_rejected_before_execution": 3,
                      "changed_decimal_result_rejected": True, "optimized": bool(sys.flags.optimize)}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("Decimal controls rejected: " + str(error)) from error
