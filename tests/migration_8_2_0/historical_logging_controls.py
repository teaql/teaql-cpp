#!/usr/bin/env python3
"""Qualify exact historical logging receipt consumption and corruption rejection."""
import argparse
import copy
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

import historical_logging_contract as c


def rejects(callback):
    try:
        callback()
    except (c.ContractError, OSError, ValueError, TypeError, KeyError, ET.ParseError):
        return
    raise RuntimeError("Corrupt historical logging evidence was admitted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--record-directory", type=Path, required=True)
    args = parser.parse_args()
    evidence = args.record_directory.resolve()
    lock = c.original.validate_lock(c.original.checked_json(c.LOCK.read_text()))
    good = c.original.checked_json((evidence/"report.json").read_text())
    c.validate_evidence(good, lock, evidence)
    spec = importlib.util.spec_from_file_location("historical_logging_contract_imported", Path(c.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    bad_locks = [None, [], {}, True]
    for change in [lambda x: x.update(schema="invented"), lambda x: x["cpp"].update(commit="0"*40),
                   lambda x: x["profiles"].pop(), lambda x: x["profiles"][0]["targets"].pop(),
                   lambda x: x["profiles"][0]["tests"].pop(), lambda x: x["profiles"][0]["fixture_closure"].reverse(),
                   lambda x: x.update(utility_sha256="0"*64), lambda x: x.update(toolchains_lock_sha256="0"*64)]:
        value = copy.deepcopy(lock)
        change(value)
        bad_locks.append(value)
    bad_reports = [None, [], {}, True]
    for key in ["schema", "status", "exit_code", "cpp_commit", "runtime_commit", "lock_sha256",
                "runner_sha256", "utility_sha256", "consumer_sha256", "production_source_sha256", "profiles", "executed_tests"]:
        value = copy.deepcopy(good)
        del value[key]
        bad_reports.append(value)
    for key in ["production_sources_unchanged", "checkpoint_clean", "worktree_removed", "owned_directory_removed",
                "nested_repositories_absent"]:
        value = copy.deepcopy(good)
        value[key] = False
        bad_reports.append(value)
    for change in [lambda x: x.update(exit_code=False), lambda x: x.update(whole_stage_complete=True),
                   lambda x: x.update(owned_directory=str(c.ROOT)), lambda x: x["profiles"].reverse(),
                   lambda x: x["profiles"].pop(), lambda x: x["executed_tests"].pop(),
                   lambda x: x["production_source_sha256"].pop(next(iter(x["production_source_sha256"]))),
                   lambda x: x["profiles"][0]["commands"][1]["argv"].pop(),
                   lambda x: x["profiles"][0]["commands"][2]["argv"].__setitem__(0, "invented"),
                   lambda x: x["profiles"][0]["commands"][0].update(exit_code=False),
                   lambda x: x["profiles"][0]["executed_tests"].pop(),
                   lambda x: x["profiles"][0].update(build_removed=False),
                   lambda x: x["profiles"][0].update(disposable_build_file_bytes=0),
                   lambda x: x["profiles"][0]["binaries"].pop(next(iter(x["profiles"][0]["binaries"]))),
                   lambda x: x["profiles"][0]["binaries"][next(iter(x["profiles"][0]["binaries"]))].update(bytes=True),
                   lambda x: x["profiles"][0].update(inventory_sha256="0"*64),
                   lambda x: x["profiles"][0].update(prebuild_inventory_sha256="0"*64),
                   lambda x: x["profiles"][0].update(executed_command_log_sha256="0"*64)]:
        value = copy.deepcopy(good)
        change(value)
        bad_reports.append(value)
    invalid_xml = []
    for profile in lock["profiles"]:
        data = (evidence/profile["preset"]/"results.xml").read_bytes()
        for mode in ["missing", "duplicate", "error", "skipped", "wrong_count", "prefix_count"]:
            value = ET.fromstring(data)
            parent = next(element for element in value.iter() if any(child.tag == "testcase" for child in element))
            case = next(child for child in parent if child.tag == "testcase")
            if mode == "missing":
                parent.remove(case)
            elif mode == "duplicate":
                parent.append(copy.deepcopy(case))
            elif mode in {"error", "skipped"}:
                ET.SubElement(case, mode)
            else:
                selected = next(element for element in value.iter("testcase") if element.get("name").endswith("log_manager_rust_parity"))
                output = selected.find("system-out")
                output.text = output.text.replace("94/94", "0/94") if mode == "wrong_count" else "prefix"+output.text
            invalid_xml.append((ET.tostring(value), profile))
    for module in [c, imported]:
        module.validate_executed_commands('Command: "/owned/program" "literal value"\n', [["/owned/program", "literal value"]])
        for raw in ['', 'Command: "/owned/program"\n',
                    'Command: "/owned/program" "literal value"\nCommand: "/owned/program" "literal value"\n']:
            rejects(lambda: module.validate_executed_commands(raw, [["/owned/program", "literal value"]]))
        module.validate_evidence(good, lock, evidence)
        for value in bad_locks:
            rejects(lambda: module.original.validate_lock(value))
        for value in bad_reports:
            rejects(lambda: module.validate_evidence(value, lock, evidence))
        rejects(lambda: module.validate_evidence(good, lock, evidence, "invented"))
        for contents, profile in invalid_xml:
            rejects(lambda: module.validate_observer_outputs(contents, profile))
    with tempfile.TemporaryDirectory(prefix="teaql_historical_logging_controls_") as directory:
        owned = Path(directory)
        bad_lock = owned/"bad.json"
        bad_lock.write_text("{}")
        marker = owned/"compiled"
        cmake = owned/"cmake"
        cmake.write_text("#!/usr/bin/env python3\nfrom pathlib import Path\nPath("+repr(str(marker))+").write_text('called')\nraise SystemExit(1)\n")
        cmake.chmod(0o700)
        environment = dict(os.environ)
        environment["PATH"] = str(owned)+os.pathsep+environment.get("PATH", "")
        flags = ["-O"] if sys.flags.optimize else []
        wrapper = c.ROOT/"tests/migration_8_2_0/historical_logging_acceptance.py"
        commands = [[sys.executable, *flags, str(wrapper), "--lock", str(bad_lock), "--record-directory", str(owned/"never")],
                    [sys.executable, *flags, str(wrapper), "--check-test", "invented", "--record-directory", str(owned/"never")],
                    [sys.executable, *flags, str(wrapper), "--check-test", "", "--record-directory", str(owned/"never")],
                    [sys.executable, *flags, str(Path(c.original.__file__)), "--lock", str(bad_lock), "--record-directory", str(owned/"never")]]
        for command in commands:
            result = subprocess.run(command, env=environment, capture_output=True, text=True)
            if result.returncode == 0 or marker.exists() or (owned/"never").exists():
                raise RuntimeError("Invalid historical input caused execution or publication")
        valid = subprocess.run([sys.executable, *flags, str(wrapper), "--record-directory", str(evidence), "--reuse-checked"], env=environment, capture_output=True, text=True)
        if valid.returncode != 0 or marker.exists():
            raise RuntimeError("Complete immutable historical evidence could not be reused without compilation: "+valid.stderr)
    print(json.dumps({"optimized": sys.flags.optimize, "invalid_locks": len(bad_locks),
        "invalid_receipts": len(bad_reports), "invalid_junit_inputs": len(invalid_xml),
        "direct_and_imported_helpers": True, "invalid_cli_before_execution": len(commands),
        "valid_cache_without_compilation": True, "owned_controls_removed": not owned.exists()}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, RuntimeError) as error:
        raise SystemExit("Historical logging controls rejected: "+str(error)) from error
