#!/usr/bin/env python3
"""Exercise imported validation, executable differences and stderr boundaries."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import sqlite_decimal_integration_contract as c


def rejected(function, *args, **kwargs):
    try:
        function(*args, **kwargs)
    except c.ContractError:
        return
    raise c.ContractError("A corrupted integration input was accepted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    corpus = c.strict_json(c.CORPUS.read_text())
    cases = c.validate_corpus(corpus)
    record = c.strict_json(args.expected.read_text())
    expected = c.validate_expected(record, cases)
    actual = c.observe(args.cpp, cases)
    c.require(c.same(expected, actual), "Establish the successful real comparison before corruption controls")
    count = 0
    for change in [lambda value: value.update(schema="bad"),
                   lambda value: value.update(runtime_commit="0" * 40),
                   lambda value: value["cases"].pop(),
                   lambda value: value["cases"].reverse(),
                   lambda value: value["cases"].append(copy.deepcopy(value["cases"][0])),
                   lambda value: value["cases"][0]["input"].update(mask="true"),
                   lambda value: value["cases"][0].update(name="different")]:
        value = copy.deepcopy(corpus)
        change(value)
        rejected(c.validate_corpus, value)
        count += 1
    for change in [lambda value: value.update(schema="bad"),
                   lambda value: value.update(runtime_commit="0" * 40),
                   lambda value: value.update(corpus_sha256="0" * 64),
                   lambda value: value.update(fixture_sha256="0" * 64),
                   lambda value: value["source_sha256"].clear(),
                   lambda value: value["source_sha256"].update({c.SOURCES[0]: "0" * 64}),
                   lambda value: value["observations"].pop(),
                   lambda value: value["observations"].reverse(),
                   lambda value: value["observations"][0].update(name="different"),
                   lambda value: value["observations"][0].update(extra=True),
                   lambda value: value["observations"][0].update(output={}),
                   lambda value: value["observations"][0]["output"].update(sql=None),
                   lambda value: value["observations"][0]["output"].update(params=None),
                   lambda value: value["observations"][0]["output"].update(policies=["UnknownPolicy"]),
                   lambda value: value["observations"][0]["output"].pop("policies")]:
        value = copy.deepcopy(record)
        change(value)
        rejected(c.validate_expected, value, cases)
        count += 1
    for mode, field, bad in [("ensure", "schema", {}), ("ensure", "autocommit", 1),
                             ("raw", "rows", {}), ("execute", "rows", [{"total": 1}])]:
        value = copy.deepcopy(record)
        index = next(i for i, case in enumerate(cases) if case["input"]["mode"] == mode
                     and field in value["observations"][i]["output"])
        value["observations"][index]["output"][field] = bad
        rejected(c.validate_expected, value, cases)
        count += 1
    for invalid in ['{"schema":1,"schema":2}', '{"value":NaN}', '{"value":Infinity}']:
        rejected(c.strict_json, invalid)
        count += 1
    comparator = Path(__file__).with_name("compare_sqlite_decimal_integration.py")
    python = [sys.executable, *( ["-O"] if sys.flags.optimize else [])]
    with tempfile.TemporaryDirectory(prefix="teaql_decimal_integration_controls_") as owned:
        directory = Path(owned)
        marker = directory / "executed"
        probe = directory / "probe"
        probe.write_text(f"#!{sys.executable}\nfrom pathlib import Path\nPath({str(marker)!r}).write_text('unexpected')\n")
        probe.chmod(0o700)
        invalid_expected = directory / "expected.json"
        broken = copy.deepcopy(record)
        broken["runtime_commit"] = "0" * 40
        for content in [json.dumps(broken), '{"schema":1,"schema":2}', json.dumps({**record, "observations": []})]:
            invalid_expected.write_text(content)
            result = subprocess.run([*python, str(comparator), "--cpp", str(probe), "--expected", str(invalid_expected)],
                                    text=True, capture_output=True, timeout=30)
            c.require(result.returncode != 0 and not marker.exists(), "Invalid reference must fail before executing a candidate")
        broken = copy.deepcopy(record)
        index = next(i for i, item in enumerate(broken["observations"]) if item["output"].get("rows"))
        row = broken["observations"][index]["output"]["rows"][0]
        row[next(iter(row))] = "Decimal(999999.00)"
        c.validate_expected(broken, cases)
        invalid_expected.write_text(json.dumps(broken))
        result = subprocess.run([*python, str(comparator), "--cpp", str(args.cpp.resolve()), "--expected", str(invalid_expected)],
                                text=True, capture_output=True, timeout=60)
        c.require(result.returncode != 0 and "integration mismatches" in result.stderr,
                  "A structurally valid changed typed result must fail the real comparison")
        observations = "".join(json.dumps(item) + "\n" for item in expected)
        for notice, original, accepted in [("", False, True), ("", True, True),
                (c.SDK_NOTICE, True, True), (c.SDK_NOTICE, False, False),
                (c.SDK_NOTICE * 2, True, False), ("unrelated diagnostic\n", True, False)]:
            probe.write_text(f"#!{sys.executable}\nimport sys\nsys.stdin.read()\nsys.stdout.write({observations!r})\nsys.stderr.write({notice!r})\n")
            if accepted:
                c.require(c.same(c.observe(probe, cases, original=original), expected), "Allowed stderr changed the observations")
            else:
                rejected(c.observe, probe, cases, original=original)
    print(json.dumps({"imported_corruptions_rejected": count, "cli_rejected_before_execution": 3,
                      "changed_typed_result_rejected": True, "stderr_boundary_controls": 6,
                      "optimized": bool(sys.flags.optimize)}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("Decimal integration controls rejected: " + str(error)) from error
