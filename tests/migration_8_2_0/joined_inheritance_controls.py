#!/usr/bin/env python3
"""Qualify unconditional imported validation and real negative comparisons."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import joined_inheritance_contract as c


def rejected(function, *args, **kwargs):
    try:
        function(*args, **kwargs)
    except c.ContractError:
        return
    raise c.ContractError("A corrupted inheritance input was accepted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    corpus = c.strict_json(c.CORPUS.read_text())
    cases = c.validate_corpus(corpus)
    record = c.strict_json(args.expected.read_text())
    expected = c.validate_expected(record, cases)
    c.require(c.same(expected, c.observe(args.cpp, cases)), "Establish the successful real comparison before corruptions")
    count = 0
    for change in [lambda d: d.update(schema="bad"), lambda d: d.update(runtime_commit="0" * 40),
                   lambda d: d["cases"].pop(), lambda d: d["cases"].reverse(),
                   lambda d: d["cases"][0]["input"].update(depth=65), lambda d: d["cases"][0].update(name="bad")]:
        broken = copy.deepcopy(corpus)
        change(broken)
        rejected(c.validate_corpus, broken)
        count += 1
    for change in [lambda d: d.update(schema="bad"), lambda d: d.update(runtime_commit="0" * 40),
                   lambda d: d.update(corpus_sha256="0" * 64), lambda d: d.update(fixture_sha256="0" * 64),
                   lambda d: d["source_sha256"].clear(), lambda d: d["observations"].pop(),
                   lambda d: d["observations"].reverse(), lambda d: d["observations"][0].update(extra=True),
                   lambda d: d["observations"][0].update(output={}), lambda d: d["observations"][0]["output"].update(leaf=[]),
                   lambda d: d["observations"][0]["output"]["leaf"].update(fields={}),
                   lambda d: d["observations"][0]["output"]["leaf"]["fields"][0].update(id=1),
                   lambda d: d["observations"][0]["output"]["leaf"]["fields"][0].update(type="unsupported"),
                   lambda d: d["observations"][0]["output"]["leaf"].update(children={}),
                   lambda d: d["observations"][0]["output"]["leaf"].update(children=[{"name":"Child","table":"child","id":1}])]:
        broken = copy.deepcopy(record)
        change(broken)
        rejected(c.validate_expected, broken, cases)
        count += 1
    for mode, key, invalid in [("ensure", "schema", {}), ("ensure", "autocommit", 1),
                               ("read", "rows", [{"id": 1}]), ("ids", "ids", [True]),
                               ("ids", "new", "true"), ("policies", "policies", {}),
                               ("compile", "params", None), ("compile", "policies", ["invalid"]),
                               ("ids", "spaces", [1]), ("read", "chunks", [True])]:
        broken = copy.deepcopy(record)
        index = next(i for i, case in enumerate(cases) if case["input"]["mode"] == mode and key in broken["observations"][i]["output"])
        broken["observations"][index]["output"][key] = invalid
        rejected(c.validate_expected, broken, cases)
        count += 1
    for value in ['{"x":1,"x":2}', '{"x":NaN}', '{"x":Infinity}']:
        rejected(c.strict_json, value)
        count += 1
    python = [sys.executable, *(["-O"] if sys.flags.optimize else [])]
    comparator = Path(__file__).with_name("compare_joined_inheritance.py")
    with tempfile.TemporaryDirectory(prefix="teaql_joined_controls_") as owned:
        directory = Path(owned)
        marker = directory / "executed"
        probe = directory / "probe"
        probe.write_text(f"#!{sys.executable}\nfrom pathlib import Path\nPath({str(marker)!r}).write_text('unexpected')\n")
        probe.chmod(0o700)
        path = directory / "expected.json"
        for value in [{**record, "runtime_commit": "0" * 40}, {**record, "observations": []}, {**record, "source_sha256": {}}]:
            path.write_text(json.dumps(value))
            result = subprocess.run([*python, str(comparator), "--cpp", str(probe), "--expected", str(path)], text=True, capture_output=True, timeout=30)
            c.require(result.returncode != 0 and not marker.exists(), "Invalid references must fail before candidate execution")
        broken = copy.deepcopy(record)
        index = next(i for i, item in enumerate(broken["observations"]) if item["output"].get("rows"))
        row = broken["observations"][index]["output"]["rows"][0]
        row[next(iter(row))] = "I64(999999)"
        c.validate_expected(broken, cases)
        path.write_text(json.dumps(broken))
        result = subprocess.run([*python, str(comparator), "--cpp", str(args.cpp.resolve()), "--expected", str(path)], text=True, capture_output=True, timeout=90)
        c.require(result.returncode != 0 and "inheritance mismatches" in result.stderr, "A real changed typed row must be rejected")
        lines = "".join(json.dumps(item) + "\n" for item in expected)
        for stderr, original, accepted in [("", False, True), ("", True, True), (c.SDK_NOTICE, True, True),
                (c.SDK_NOTICE, False, False), (c.SDK_NOTICE * 2, True, False), ("unknown diagnostic\n", True, False)]:
            probe.write_text(f"#!{sys.executable}\nimport sys\nsys.stdin.read()\nsys.stdout.write({lines!r})\nsys.stderr.write({stderr!r})\n")
            if accepted:
                c.require(c.same(c.observe(probe, cases, original=original), expected), "Allowed startup projection changed the observations")
            else:
                rejected(c.observe, probe, cases, original=original)
    print(json.dumps({"imported_corruptions_rejected": count, "cli_rejected_before_execution": 3,
                      "changed_typed_result_rejected": True, "stderr_boundary_controls": 6, "optimized": bool(sys.flags.optimize)}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("Inheritance controls rejected: " + str(error)) from error
