#!/usr/bin/env python3
"""Corruption and command-line controls for imported kernel validators."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import sqlite_statistical_kernels_contract as c


def rejected(function, value, *arguments):
    try:
        function(value, *arguments)
    except c.ContractError:
        return
    raise c.ContractError("A corrupted SQLite kernel contract was accepted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=Path, required=True)
    parser.add_argument("--cpp", type=Path, required=True)
    args = parser.parse_args()
    corpus = c.strict_json(c.CORPUS.read_text())
    cases = c.validate_corpus(corpus)
    record = c.strict_json(args.expected.read_text())
    c.validate_expected(record, cases)
    corruptions = 0
    for change in [lambda value: value.update(schema="wrong"),
                   lambda value: value.update(runtime_commit="0" * 40),
                   lambda value: value["cases"].pop(),
                   lambda value: value["cases"].reverse(),
                   lambda value: value["cases"][0].update(sql="SELECT 1"),
                   lambda value: value["cases"].append(copy.deepcopy(value["cases"][0]))]:
        broken = copy.deepcopy(corpus)
        change(broken)
        rejected(c.validate_corpus, broken)
        corruptions += 1
    changes = [lambda value: value.update(schema="wrong"),
               lambda value: value.update(runtime_commit="0" * 40),
               lambda value: value.update(corpus_sha256="0" * 64),
               lambda value: value.update(fixture_sha256="0" * 64),
               lambda value: value["source_sha256"].clear(),
               lambda value: value["source_sha256"].update({c.SOURCES[0]: "0" * 64}),
               lambda value: value["observations"].pop(),
               lambda value: value["observations"].reverse(),
               lambda value: value["observations"][0].update(name="wrong"),
               lambda value: value["observations"][0].update(rows={})]
    for change in changes:
        broken = copy.deepcopy(record)
        change(broken)
        rejected(c.validate_expected, broken, cases)
        corruptions += 1
    real = next(index for index, item in enumerate(record["observations"])
                if item.get("rows") and item["rows"][0][0].get("kind") == "real")
    integer = next(index for index, item in enumerate(record["observations"])
                   if item.get("rows") and item["rows"][0][0].get("kind") == "integer")
    error = next(index for index, item in enumerate(record["observations"]) if "error" in item)
    for index, key, values in [(real, "bits", [True, "7ff0000000000000", "00", "xyz"]),
                               (integer, "value", [1, "9223372036854775808", "-0"]),
                               (error, "code", [True, 0]),
                               (error, "error", ["KERNEL_PRIVATE_CANARY", ""])]:
        for value in values:
            broken = copy.deepcopy(record)
            target = broken["observations"][index]
            if index != error:
                target = target["rows"][0][0]
            target[key] = value
            rejected(c.validate_expected, broken, cases)
            corruptions += 1
    for invalid in ['{"schema":1,"schema":2}', '{"n":NaN}', '{"n":Infinity}']:
        rejected(c.strict_json, invalid)
        corruptions += 1
    comparator = Path(__file__).with_name("compare_sqlite_statistical_kernels.py")
    flags = ["-O"] if sys.flags.optimize else []
    with tempfile.TemporaryDirectory(prefix="teaql_sqlite_kernel_controls_") as directory:
        owned = Path(directory)
        marker = owned / "executed"
        fake = owned / "observer"
        fake.write_text("#!" + sys.executable + "\nfrom pathlib import Path\nPath(" + repr(str(marker)) + ").touch()\n")
        fake.chmod(0o700)
        bad = owned / "bad.json"
        bad.write_text("{}\n")
        for arguments in [[], ["--cpp", str(fake)], ["--cpp", str(fake), "--expected", str(bad)]]:
            step = subprocess.run([sys.executable, *flags, str(comparator), *arguments], capture_output=True, text=True)
            c.require(step.returncode != 0 and not marker.exists(), "Invalid CLI/evidence executed an observer")
        changed = copy.deepcopy(record)
        changed["observations"][real]["rows"][0][0]["bits"] = "3ff0000000000000"
        c.require(not c.same(changed, record), "The semantic corruption must change the reference")
        c.validate_expected(changed, cases)
        bad.write_text(json.dumps(changed))
        step = subprocess.run([sys.executable, *flags, str(comparator), "--cpp", str(args.cpp.resolve()),
                               "--expected", str(bad)], capture_output=True, text=True)
        c.require(step.returncode != 0 and "mismatches" in step.stderr,
                  "A well-formed changed numeric result must fail actual comparison")
    print(json.dumps({"imported_corruptions_rejected": corruptions, "cli_rejected_before_execution": 3,
                      "changed_numeric_result_rejected": True, "optimized": bool(sys.flags.optimize)}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("SQLite kernel controls rejected: " + str(error)) from error
