#!/usr/bin/env python3
"""Verify current CTest routes by baseline, without claiming runtime parity."""

import argparse
import copy
from pathlib import Path
import subprocess
import sys

from historical_inmemory import ContractError, LOCK, ROOT, checked_json, require, validate_lock


def validate_registration(document, build):
    rows = document.get("tests") if isinstance(document, dict) else None
    require(isinstance(rows, list), "CTest test registrations are required")
    tests = {row["name"]: row for row in rows}
    require(len(tests) == len(rows), "CTest test names must be unique")
    lock = validate_lock(checked_json(LOCK.read_text()))
    modules = "module_inmemory_context_contracts" in tests
    delegated = [name for name in lock["selected_tests"] if name not in ("inmemory_context_contracts", "module_inmemory_context_contracts") and (modules or not name.startswith("module_"))]
    fixture = "historical_inmemory_5_0_6"
    evidence = str(build.resolve() / "historical_evidence/inmemory_5_0_6")
    program = str(ROOT / "tests/migration_8_2_0/historical_inmemory.py")
    setup = tests.get("historical_5_0_6_inmemory_checkpoint")
    require(isinstance(setup, dict), "The original checkpoint execution needs a CTest fixture")
    command = setup.get("command", [])
    require(len(command) == 6 and command[1:] == ["-B", program, "--record-directory", evidence, "--reuse-checked"], "Incorrect checkpoint execution command")
    python = command[0]
    owners = []
    for name, row in tests.items():
        properties = {item["name"]: item["value"] for item in row.get("properties", [])}
        if fixture in properties.get("FIXTURES_SETUP", []):
            owners.append(name)
    require(owners == ["historical_5_0_6_inmemory_checkpoint"], "A unique historical fixture owner is required")
    for name in delegated:
        require(name in tests, "A retained original test lost its historical route")
        row = tests[name]
        properties = {item["name"]: item["value"] for item in row.get("properties", [])}
        require(row.get("command") == [python, "-B", program, "--record-directory", evidence, "--check-test", name], "Original observations must use their locked historical receipt")
        require(properties.get("FIXTURES_REQUIRED") == [fixture] and set(properties.get("LABELS", [])) == {"historical_5_0_6", "historical_native64", "inmemory"}, "Historical roles and fixture requirements must be explicit")
    active = [name for name in tests if name.startswith("migration_8_2_0_inmemory_") or name in ("inmemory_context_contracts", "module_inmemory_context_contracts")]
    require(active, "Current fallible runtime checks must remain registered")
    for name in active:
        row = tests[name]
        properties = {item["name"]: item["value"] for item in row.get("properties", [])}
        require(not set(properties.get("LABELS", [])) & {"historical_5_0_6", "historical_native64"} and fixture not in properties.get("FIXTURES_REQUIRED", []) and program not in row.get("command", []), "Active runtime checks cannot be relabeled as historical replay")
    return {"delegated_tests": delegated, "active_runtime_tests": active, "fixture": fixture}


def controls(document, build):
    selected = validate_registration(document, build)
    for mode in ("missing_test", "missing_fixture", "wrong_program", "wrong_label", "wrong_dependency", "active_relabel", "duplicate_name"):
        changed = copy.deepcopy(document)
        tests = {row["name"]: row for row in changed["tests"]}
        legacy = tests[selected["delegated_tests"][0]]
        if mode == "missing_test":
            changed["tests"].remove(legacy)
        elif mode == "missing_fixture":
            changed["tests"].remove(tests["historical_5_0_6_inmemory_checkpoint"])
        elif mode == "wrong_program":
            legacy["command"][2] = "unreviewed.py"
        elif mode in ("wrong_label", "wrong_dependency"):
            name = "LABELS" if mode == "wrong_label" else "FIXTURES_REQUIRED"
            next(item for item in legacy["properties"] if item["name"] == name)["value"] = []
        elif mode == "active_relabel":
            tests[selected["active_runtime_tests"][0]].setdefault("properties", []).append({"name": "LABELS", "value": ["historical_5_0_6"]})
        else:
            changed["tests"].append(legacy)
        try:
            validate_registration(changed, build)
        except ContractError:
            continue
        raise ContractError("Accepted registration corruption: " + mode)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--controls", action="store_true")
    arguments = parser.parse_args()
    document = checked_json(subprocess.check_output(["ctest", "--test-dir", str(arguments.build_dir), "--show-only=json-v1"], text=True))
    result = validate_registration(document, arguments.build_dir)
    if arguments.controls:
        controls(document, arguments.build_dir)
    print(f"Historical in-memory routes: {len(result['delegated_tests'])}; active runtime checks: {len(result['active_runtime_tests'])}; registration only")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ContractError, OSError, subprocess.SubprocessError) as failure:
        print("Historical routing rejected: " + str(failure), file=sys.stderr)
        raise SystemExit(1)
