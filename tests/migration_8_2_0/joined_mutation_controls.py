#!/usr/bin/env python3
"""Exercise imported validators, pre-execution admission and actual mutation comparisons."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import joined_mutation_contract as c


def rejected(function, *args, **kwargs):
    try:
        function(*args, **kwargs)
    except c.ContractError:
        return
    raise c.ContractError("A corrupted joined-mutation input was accepted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    corpus = c.strict_json(c.CORPUS.read_text())
    cases = c.validate_corpus(corpus)
    record = c.strict_json(args.expected.read_text())
    expected = c.validate_expected(record, cases)
    c.require(c.same(expected, c.observe(args.cpp, cases)), "Establish the successful real comparison first")
    count = 0
    for change in [lambda v: v.update(schema="invalid"), lambda v: v.update(runtime_commit="0" * 40),
                   lambda v: v["cases"].pop(), lambda v: v["cases"].reverse(),
                   lambda v: v["cases"][0]["input"].update(depth=64),
                   lambda v: v["cases"][0]["input"].update(form="unknown")]:
        broken = copy.deepcopy(corpus)
        change(broken)
        rejected(c.validate_corpus, broken)
        count += 1
    for change in [lambda v: v.update(schema="invalid"), lambda v: v.update(runtime_commit="0" * 40),
                   lambda v: v.update(corpus_sha256="0" * 64), lambda v: v.update(fixture_sha256="0" * 64),
                   lambda v: v.update(basis_sha256="0" * 64), lambda v: v.update(extension_sha256="0" * 64),
                   lambda v: v["source_sha256"].clear(), lambda v: v["observations"].pop(),
                   lambda v: v["observations"].reverse(), lambda v: v["observations"][0].update(extra=1)]:
        broken = copy.deepcopy(record)
        change(broken)
        rejected(c.validate_expected, broken, cases)
        count += 1

    def first(v):
        return v["observations"][0]["output"]

    def diagnostic(v):
        return first(v)["attempts"][0]["result"]["metadata"]

    for change in [lambda v: first(v).update(autocommit=1), lambda v: first(v)["before"].clear(),
                   lambda v: first(v)["before"].update(School={}), lambda v: first(v)["attempts"].clear(),
                   lambda v: first(v)["attempts"][0].update(committed=1),
                   lambda v: first(v)["attempts"][0]["after"].clear(),
                   lambda v: first(v)["attempts"][0]["result"].update(affected=True),
                   lambda v: first(v)["attempts"][0]["result"].update(generated={"id": 1}),
                   lambda v: first(v)["attempts"][0]["result"].update(snapshot=[]),
                   lambda v: first(v)["attempts"][0].update(events={}),
                   lambda v: diagnostic(v).update(affected=True),
                   lambda v: diagnostic(v).update(params=None),
                   lambda v: diagnostic(v).update(policies=["invalid"]),
                   lambda v: diagnostic(v).update(operation="invalid"),
                   lambda v: diagnostic(v).update(outcome="invalid"),
                   lambda v: diagnostic(v).update(trace=[{"kind": "AuditReason"}]),
                   lambda v: diagnostic(v).update(secrets=[1]),
                   lambda v: diagnostic(v).update(forced_secrets={}),
                   lambda v: first(v)["attempts"][0]["result"]["metadata"].update(statements=[{}])]:
        broken = copy.deepcopy(record)
        change(broken)
        rejected(c.validate_expected, broken, cases)
        count += 1
    for raw in ['{"x":1,"x":2}', '{"x":NaN}', '{"x":Infinity}']:
        rejected(c.strict_json, raw)
        count += 1
    python = [sys.executable, *(["-O"] if sys.flags.optimize else [])]
    comparator = Path(__file__).with_name("compare_joined_mutation.py")
    with tempfile.TemporaryDirectory(prefix="teaql_joined_write_controls_") as owned:
        directory = Path(owned)
        marker = directory / "executed"
        probe = directory / "probe"
        probe.write_text(f"#!{sys.executable}\nfrom pathlib import Path\nPath({str(marker)!r}).write_text('unexpected')\n")
        probe.chmod(0o700)
        path = directory / "expected.json"
        for invalid in [{**record, "runtime_commit": "0" * 40}, {**record, "observations": []},
                        {**record, "extension_sha256": "0" * 64}]:
            path.write_text(json.dumps(invalid))
            result = subprocess.run([*python, str(comparator), "--cpp", str(probe), "--expected", str(path)],
                                    text=True, capture_output=True, timeout=30)
            c.require(result.returncode != 0 and not marker.exists(), "Invalid references must fail before executing the candidate")
        for change in [lambda a: a["after"]["School"][-1].update(name='Text("changed")'),
                       lambda a: a["result"]["snapshot"].update(name='Text("changed")'),
                       lambda a: a["result"]["metadata"].update(sql="SELECT an_unrelated_statement"),
                       lambda a: a["result"]["metadata"]["policies"].__setitem__(0, "Credential"),
                       lambda a: a["result"]["metadata"]["trace"][0].update(comment="Changed trace intent"),
                       lambda a: a["result"]["metadata"]["secrets"].append("unrelated_secret")]:
            broken = copy.deepcopy(record)
            change(first(broken)["attempts"][0])
            c.validate_expected(broken, cases)
            path.write_text(json.dumps(broken))
            result = subprocess.run([*python, str(comparator), "--cpp", str(args.cpp.resolve()), "--expected", str(path)],
                                    text=True, capture_output=True, timeout=90)
            c.require(result.returncode != 0 and "mutation mismatches" in result.stderr,
                      "Changed physical rows, snapshots, SQL, privacy and trace observations must fail")
        lines = directory / "output.jsonl"
        lines.write_text("".join(json.dumps(item) + "\n" for item in expected))
        for stderr, original, accepted in [("", False, True), ("", True, True), (c.SDK_NOTICE, True, True),
                (c.SDK_NOTICE, False, False), (c.SDK_NOTICE * 2, True, False), ("unknown diagnostic\n", True, False)]:
            probe.write_text(f"#!{sys.executable}\nimport sys\nfrom pathlib import Path\nsys.stdin.read()\nsys.stdout.write(Path({str(lines)!r}).read_text())\nsys.stderr.write({stderr!r})\n")
            if accepted:
                c.require(c.same(c.observe(probe, cases, original=original), expected), "Allowed startup projection changed the observations")
            else:
                rejected(c.observe, probe, cases, original=original)
    print(json.dumps({"imported_corruptions_rejected": count, "cli_rejected_before_execution": 3,
                      "changed_semantic_observations_rejected": 6, "stderr_boundary_controls": 6,
                      "optimized": bool(sys.flags.optimize)}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("Joined mutation controls rejected: " + str(error)) from error
