#!/usr/bin/env python3
"""Exercise strict historical consumption with ordinary and optimized Python."""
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

import historical_entity_runtime_contract as c


def rejects(callback):
    try:
        callback()
    except (c.ContractError, OSError, ValueError, TypeError, KeyError, ET.ParseError):
        return
    raise c.ContractError("Corrupt historical entity-runtime evidence was admitted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--record-directory", type=Path, required=True)
    args = parser.parse_args()
    evidence = args.record_directory.resolve()
    lock = c.original.validate_lock(c.original.strict_json(c.original.LOCK.read_text()))
    good = c.original.strict_json((evidence / "report.json").read_text())
    c.validate_evidence(good, lock, evidence)
    spec = importlib.util.spec_from_file_location("historical_entity_runtime_contract_imported", Path(c.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    bad_locks = [None, [], {}, True]
    for change in [lambda x: x.update(schema="invented"), lambda x: x["cpp"].update(commit="0" * 40),
                   lambda x: x["profiles"].pop(), lambda x: x["profiles"][0]["targets"].pop(),
                   lambda x: x["profiles"][0]["tests"].pop(), lambda x: x["profiles"][0]["fixture_closure"].reverse(),
                   lambda x: x.update(registry_sha256="0" * 64), lambda x: x.update(toolchains_lock_sha256="0" * 64)]:
        value = copy.deepcopy(lock)
        change(value)
        bad_locks.append(value)
    bad_reports = [None, [], {}, True]
    for key in ["schema", "status", "exit_code", "cpp_commit", "runtime_commit", "lock_sha256",
                "runner_sha256", "support_sha256", "consumer_sha256", "production_source_sha256", "profiles",
                "executed_tests", "location_adapters", "audited_input_sha256"]:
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
                   lambda x: x.update(consumer_sha256="0" * 64), lambda x: x.update(audited_input_sha256={}),
                   lambda x: next(iter(x["location_adapters"].values())).update(restored=False),
                   lambda x: x["audited_input_sha256"].pop(next(iter(x["audited_input_sha256"]))),
                   lambda x: x["profiles"][0]["commands"][1]["argv"].pop(),
                   lambda x: x["profiles"][0]["commands"][2]["argv"].__setitem__(0, "invented"),
                   lambda x: x["profiles"][0]["commands"][0].update(exit_code=False),
                   lambda x: x["profiles"][0]["executed_tests"].pop(),
                   lambda x: x["profiles"][0].update(build_removed=False),
                   lambda x: x["profiles"][0].update(disposable_build_file_bytes=0),
                   lambda x: x["profiles"][0]["binaries"].pop(next(iter(x["profiles"][0]["binaries"]))),
                   lambda x: x["profiles"][0]["binaries"][next(iter(x["profiles"][0]["binaries"]))].update(bytes=True),
                   lambda x: x["profiles"][0].update(inventory_sha256="0" * 64),
                   lambda x: x["profiles"][0].update(prebuild_inventory_sha256="0" * 64),
                   lambda x: x["profiles"][0].update(executed_command_log_sha256="0" * 64)]:
        value = copy.deepcopy(good)
        change(value)
        bad_reports.append(value)
    invalid_xml = []
    for profile in lock["profiles"]:
        data = (evidence / profile["preset"] / "results.xml").read_bytes()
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
                selected = next(element for element in value.iter("testcase")
                                if element.get("name").endswith("entity_runtime_rust_parity"))
                output = selected.find("system-out")
                output.text = output.text.replace("241/241", "0/241") if mode == "wrong_count" else "prefix" + output.text
            invalid_xml.append((ET.tostring(value), profile))
    for module in [c, imported]:
        module.validate_evidence(good, lock, evidence)
        for value in bad_locks:
            rejects(lambda: module.original.validate_lock(value))
        for value in bad_reports:
            rejects(lambda: module.validate_evidence(value, lock, evidence))
        rejects(lambda: module.validate_evidence(good, lock, evidence, "invented"))
        for contents, profile in invalid_xml:
            rejects(lambda: module.validate_observer_outputs(contents, profile))
    with tempfile.TemporaryDirectory(prefix="teaql_historical_entity_runtime_controls_") as directory:
        owned = Path(directory)
        off_profiles = ["cross_mips", "native32", "arm64", "windows", "testing_disabled"]
        for profile in off_profiles:
            values = {"PROJECT_SOURCE_DIR": str(c.ROOT), "BUILD_TESTING": "ON", "CMAKE_CROSSCOMPILING": "OFF",
                      "CMAKE_SIZEOF_VOID_P": "8", "CMAKE_SYSTEM_NAME": "Linux", "CMAKE_SYSTEM_PROCESSOR": "x86_64"}
            if profile == "cross_mips":
                values.update(CMAKE_CROSSCOMPILING="ON", CMAKE_SYSTEM_PROCESSOR="mips")
            elif profile == "native32":
                values["CMAKE_SIZEOF_VOID_P"] = "4"
            elif profile == "arm64":
                values["CMAKE_SYSTEM_PROCESSOR"] = "aarch64"
            elif profile == "windows":
                values["CMAKE_SYSTEM_NAME"] = "Windows"
            else:
                values["BUILD_TESTING"] = "OFF"
            probe = owned / (profile + ".cmake")
            probe.write_text("\n".join("set(" + key + ' "' + value + '")' for key, value in values.items())
                             + '\ninclude("' + str(c.ROOT / "cmake/historical_entity_runtime.cmake") + '")\n'
                             + 'if(TEAQL_HISTORICAL_ENTITY_RUNTIME_ROUTING)\nmessage(FATAL_ERROR "Unexpected historical routing")\nendif()\n')
            subprocess.run(["cmake", "-P", str(probe)], check=True, capture_output=True, text=True)
        marker = owned / "executed"
        for name in ["cmake", "ctest"]:
            fake = owned / name
            fake.write_text("#!/usr/bin/env python3\nfrom pathlib import Path\nPath(" + repr(str(marker))
                            + ").write_text('called')\nraise SystemExit(1)\n")
            fake.chmod(0o700)
        env = dict(os.environ)
        env["PATH"] = str(owned) + os.pathsep + env.get("PATH", "")
        flags = ["-O"] if sys.flags.optimize else []
        command = [sys.executable, *flags, str(Path(c.original.__file__)), "--record-directory", str(owned / "never")]
        for selected in ["invented", "", "module_missing"]:
            result = subprocess.run(command + ["--check-test", selected], env=env, capture_output=True, text=True)
            c.require(result.returncode != 0 and not marker.exists() and not (owned / "never").exists(),
                      "Invalid receipt input caused execution or publication")
        # Exact source-map validation reads Git blobs; it never invokes a compiler.
        result = subprocess.run([sys.executable, *flags, str(Path(c.original.__file__)), "--record-directory",
                                 str(evidence), "--reuse-checked"], env=env, capture_output=True, text=True)
        c.require(result.returncode == 0 and not marker.exists(),
                  "Complete original evidence must be reusable without compilation: " + result.stderr)
    c.require(not owned.exists(), "Owned control outputs remain")
    print(json.dumps({"optimized": sys.flags.optimize, "invalid_locks": len(bad_locks),
        "invalid_receipts": len(bad_reports), "invalid_junit_inputs": len(invalid_xml),
        "direct_and_imported_helpers": True, "invalid_cli_before_execution": 3,
        "valid_cache_without_compilation": True, "routing_disabled_profiles": off_profiles,
        "owned_controls_removed": True}))


if __name__ == "__main__":
    main()
