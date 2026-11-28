#!/usr/bin/env python3
"""Check historical replay admission without relaxing immutable expectations."""

import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

import historical_inmemory as gate


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def rejected(function, *arguments):
    try:
        function(*arguments)
    except gate.ContractError:
        return
    raise RuntimeError("A corrupted historical replay input was accepted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--record-directory", type=Path, required=True)
    arguments = parser.parse_args()
    lock = gate.validate_lock(gate.checked_json(gate.LOCK.read_text()))
    report = gate.checked_json((arguments.record_directory / "report.json").read_text())
    gate.validate_report(report, lock)
    for name in lock["selected_tests"]:
        gate.validate_report(report, lock, name)
    rejected(gate.checked_json, '{"name":1,"name":2}')
    rejected(gate.checked_json, '{"number":NaN}')
    for member, value in (("profiles", []), ("targets", []), ("selected_tests", []), ("toolchains_lock_sha256", False)):
        changed = copy.deepcopy(lock)
        changed[member] = value
        rejected(gate.validate_lock, changed)
    changed = copy.deepcopy(lock)
    changed["cpp"]["commit"] = "0" * 40
    rejected(gate.validate_lock, changed)
    for member, value in (("exit_code", False), ("exit_code", 1), ("status", "running"),
                          ("cpp_commit", "0" * 40), ("runner_sha256", "0" * 64),
                          ("production_worktree_unchanged", False), ("worktree_removed", False),
                          ("owned_directory_removed", False), ("profiles", []), ("executed_tests", [])):
        changed = copy.deepcopy(report)
        changed[member] = value
        rejected(gate.validate_report, changed, lock)
    for mutation in ("missing_command", "bool_exit", "wrong_configuration", "missing_binary", "bad_binary_hash", "missing_fixture", "extra_result"):
        changed = copy.deepcopy(report)
        profile = changed["profiles"][0]
        if mutation == "missing_command":
            profile["commands"].pop()
        elif mutation == "bool_exit":
            profile["commands"][0]["exit_code"] = False
        elif mutation == "wrong_configuration":
            profile["commands"][0]["argv"][-1] = "sanitize"
        elif mutation == "missing_binary":
            del profile["binaries"][next(iter(profile["binaries"]))]
        elif mutation == "bad_binary_hash":
            profile["binaries"][next(iter(profile["binaries"]))]["sha256"] = "invalid"
        elif mutation == "missing_fixture":
            profile["fixture_closure"].pop()
        else:
            profile["executed_tests"].append("unexecuted")
        rejected(gate.validate_report, changed, lock)
    changed = copy.deepcopy(report)
    changed["source_receipt_location"]["restored"] = False
    rejected(gate.validate_report, changed, lock)
    changed = copy.deepcopy(report)
    del changed["source_receipt_location"]["recorded_inputs"][next(iter(changed["source_receipt_location"]["recorded_inputs"]))]
    rejected(gate.validate_report, changed, lock)
    rejected(gate.validate_report, report, lock, "not_an_original_test")

    manifest = {"tests": [{"name": "actual", "properties": [{"name": "FIXTURES_REQUIRED", "value": ["proof"]}]},
                          {"name": "proof_setup", "properties": [{"name": "FIXTURES_SETUP", "value": ["proof"]}]}]}
    require(gate.fixture_closure(manifest, ["actual"]) == ["actual", "proof_setup"], "Required fixture closure must be retained")
    rejected(gate.fixture_closure, {"tests": manifest["tests"][:1]}, ["actual"])
    rejected(gate.fixture_closure, {"tests": manifest["tests"] + manifest["tests"][:1]}, ["actual"])
    with tempfile.TemporaryDirectory(prefix="teaql_cpp_historical_controls_") as directory:
        owned = Path(directory)
        path = owned / "results.xml"
        for mutation in ("valid", "missing", "duplicate", "failure", "skipped", "not_run"):
            root = ET.Element("testsuite")
            if mutation != "missing":
                case = ET.SubElement(root, "testcase", name="actual", status="run")
                if mutation == "duplicate":
                    ET.SubElement(root, "testcase", name="actual", status="run")
                elif mutation in ("failure", "skipped"):
                    ET.SubElement(case, mutation)
                elif mutation == "not_run":
                    case.set("status", "notrun")
            ET.ElementTree(root).write(path)
            if mutation == "valid":
                require(gate.validate_junit(path, ["actual"]) == ["actual"], "A real non-skipped JUnit result must pass")
            else:
                rejected(gate.validate_junit, path, ["actual"])
    for optimized in (False, True):
        command = [sys.executable, *(["-O"] if optimized else []), str(Path(gate.__file__)),
                   "--record-directory", str(arguments.record_directory.resolve()), "--check-test", lock["selected_tests"][0]]
        step = subprocess.run(command, text=True, capture_output=True, timeout=30)
        require(step.returncode == 0, "Valid historical CLI replay admission failed: " + step.stderr)
        command[-1] = "not_an_original_test"
        step = subprocess.run(command, text=True, capture_output=True, timeout=30)
        require(step.returncode == 1, "Unknown historical CLI test must fail")
    print(f"Historical replay controls passed; imported optimization={sys.flags.optimize}; both CLI modes verified")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
