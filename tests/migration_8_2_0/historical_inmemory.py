#!/usr/bin/env python3
"""Replay immutable 5.0.6 observers in separate original C++ frontend builds."""

import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as ET

from compare_model_json import ContractError, checked_json

ROOT = Path(__file__).resolve().parents[2]
LOCK = ROOT / "docs/parity/baselines/inmemory_v5_0_6_checkpoint.lock.json"
CPP_COMMIT = "77652acb641c07a42546b4d90240b38bafd92e61"
RUST_COMMIT = "fe82a18982415f1746df9a2cf7c42f5e9abdc6d3"
LOCATION_GATE = "scripts/verify_remaining_corpus_source_contracts_hardened_5_0_6.py"


def require(condition, message):
    if not condition:
        raise ContractError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def git(directory, *arguments):
    return subprocess.check_output(["git", "-C", str(directory), *arguments], text=True).strip()


def sha256(value):
    return isinstance(value, str) and len(value) == 64 and all(char in "0123456789abcdef" for char in value)


def source_receipt_inputs(registry):
    names = {"tests/parity/remaining_corpus_source_contracts_5_0_6.json", "upstream.lock.json",
             "scripts/corpus_input_contracts_5_0_6.py", "scripts/replay_remaining_corpus_sources_5_0_6.py",
             "scripts/reference_runtime_view_5_0_6.py", "tests/parity/compare_values.py",
             "tests/parity/query_full_state_5_0_6.rs", "tests/parity/rust_values/src/fixture_value.rs"}
    for contract in registry["contracts"]:
        names.update((contract["source"], contract["input_builder"]["path"], contract["corpus"]))
        if contract["project"]:
            names.update((contract["project"], str(Path(contract["project"]).with_name("Cargo.lock"))))
    return names


def validate_lock(value):
    fields = {"schema", "cpp", "runtime", "generator", "toolchains_lock_sha256", "profiles", "targets", "selected_tests", "scope"}
    require(isinstance(value, dict) and set(value) == fields and value["schema"] == "teaql.cpp.historical_inmemory_replay.v1", "Unknown historical replay lock")
    require(value["cpp"] == {"version": "0.1.0", "tag": "0.1.0", "commit": CPP_COMMIT}, "Wrong C++ checkpoint")
    require(value["runtime"] == {"version": "5.0.6", "reference": ".reference/teaql-rs", "commit": RUST_COMMIT}, "Wrong historical runtime")
    require(value["generator"] == {"reference": ".reference/teaql_code_gen", "commit": "45e1572c4956ca963410d8ea436ead3c8857087a"}, "Wrong historical generator")
    targets = ["teaql_inmemory_probe", "teaql_inmemory_source_probe", "teaql_original_inmemory_tests", "teaql_inmemory_tests", "teaql_module_inmemory_probe", "teaql_module_inmemory_source_probe", "teaql_module_original_inmemory_tests", "teaql_module_inmemory_tests"]
    tests = ["inmemory_context_contracts", "original_runtime_inmemory_contracts", "inmemory_rust_parity", "inmemory_source_rust_parity", "parity_inmemory_cli_admission", "parity_inmemory_cli_source_contracts", "parity_inmemory_cli_source_controls", "inmemory_cli_source_rust_parity", "module_inmemory_context_contracts", "module_original_runtime_inmemory_contracts", "module_inmemory_rust_parity", "module_inmemory_source_rust_parity", "module_parity_inmemory_cli_source_contracts"]
    require(value["targets"] == targets and value["selected_tests"] == tests, "Keep the complete original header/module surface")
    profiles = [{"preset": preset, "targets": [name for name in targets if name.startswith("teaql_module_") == module], "tests": [name for name in tests if name.startswith("module_") == module]}
                for preset, module in (("native", False), ("modules_native", True))]
    require(value["profiles"] == profiles and sha256(value["toolchains_lock_sha256"]), "Historical frontends need distinct locked builds")
    return value


def fixture_closure(manifest, selected):
    rows = manifest.get("tests") if isinstance(manifest, dict) else None
    require(isinstance(rows, list), "A CTest registration manifest is required")
    tests = {row["name"]: row for row in rows}
    require(len(tests) == len(rows) and set(selected) <= tests.keys(), "Every selected original test must be registered once")
    properties = {name: {item["name"]: item["value"] for item in row.get("properties", [])} for name, row in tests.items()}
    owners = {}
    for name, props in properties.items():
        for fixture in props.get("FIXTURES_SETUP", []):
            owners.setdefault(fixture, set()).add(name)
    included = set(selected)
    while True:
        required = {fixture for name in included for fixture in properties[name].get("FIXTURES_REQUIRED", [])}
        require(required <= owners.keys(), "A required historical fixture has no setup owner")
        expanded = included | {name for fixture in required for name in owners[fixture]}
        expanded |= {name for name, props in properties.items() if required & set(props.get("FIXTURES_CLEANUP", []))}
        if expanded == included:
            return sorted(included)
        included = expanded


def validate_junit(path, expected):
    cases = list(ET.parse(path).getroot().iter("testcase"))
    names = [case.get("name") for case in cases]
    require(names and len(names) == len(set(names)) and set(names) == set(expected), "Execute the complete original fixture closure")
    require(all(case.find("failure") is None and case.find("skipped") is None and case.get("status") in (None, "run") for case in cases), "Historical checks must pass without skips")
    return sorted(names)


def validate_report(report, lock, selected_test=None):
    require(isinstance(report, dict) and report.get("schema") == "teaql.cpp.historical_inmemory_receipt.v2", "Unknown historical replay receipt")
    require(report.get("status") == "passed" and type(report.get("exit_code")) is int and report["exit_code"] == 0, "Historical replay is not successfully complete")
    require(report.get("cpp_commit") == CPP_COMMIT and report.get("runtime_commit") == RUST_COMMIT, "Wrong historical source")
    require(report.get("lock_sha256") == digest(LOCK) and report.get("runner_sha256") == digest(Path(__file__)), "Receipt and active source identities differ")
    require(all(report.get(name) is True for name in ("production_worktree_unchanged", "source_hashes_unchanged", "worktree_removed", "owned_directory_removed")), "Source integrity and cleanup must be proven")
    require(report.get("selected_tests") == lock["selected_tests"], "Incomplete historical selection")
    profiles = report.get("profiles")
    require(isinstance(profiles, list) and len(profiles) == len(lock["profiles"]), "Both original frontends must execute")
    environment = report.get("native_registration_environment")
    registered = checked_json(gzip.decompress((ROOT / "docs/parity/executed_helper_validation_registered_5_0_6.json.gz").read_bytes()).decode())
    require(isinstance(environment, dict) and environment.get("working_directory") == str(ROOT / "build_native_current") and
            environment.get("tests") == [binding["test"] for binding in registered["bindings"]] and sha256(environment.get("sha256")) and
            environment.get("include_file") == str(Path(report["owned_directory"]) / "original_native_environment.cmake"), "Keep the exact original native auxiliary registration environment")
    executed = set()
    for expected, profile in zip(lock["profiles"], profiles):
        require(isinstance(profile, dict) and profile.get("preset") == expected["preset"] and profile.get("selected_tests") == expected["tests"], "Wrong frontend selection")
        names = profile.get("executed_tests")
        require(isinstance(names, list) and names == sorted(set(names)) and names == profile.get("fixture_closure") and set(expected["tests"]) <= set(names), "Incomplete frontend fixture closure")
        commands = profile.get("commands")
        require(isinstance(commands, list) and len(commands) == 3 and all(isinstance(item, dict) and type(item.get("exit_code")) is int and item["exit_code"] == 0 for item in commands), "All configure/build/test steps must succeed")
        configure = ["cmake", "--preset", expected["preset"]]
        if expected["preset"] == "native":
            configure.append("-DCMAKE_PROJECT_TOP_LEVEL_INCLUDES=" + environment["include_file"])
        require(commands[0].get("argv") == configure, "Wrong original configuration")
        preflight = profile.get("registration_preflight")
        require(isinstance(preflight, dict) and type(preflight.get("exit_code")) is int and preflight["exit_code"] == 0, "Original registration preflight must pass before compilation")
        require(commands[1].get("argv") == ["cmake", "--build", "--preset", expected["preset"], "--target", *expected["targets"]], "Every original executable must be built")
        binaries = profile.get("binaries")
        require(isinstance(binaries, dict) and set(binaries) == set(expected["targets"]) and all(isinstance(item, dict) and sha256(item.get("sha256")) and type(item.get("bytes")) is int and item["bytes"] > 0 for item in binaries.values()), "Original executables need complete identities")
        executed.update(names)
    require(report.get("executed_tests") == sorted(executed), "Incorrect aggregate test result")
    adapter = report.get("source_receipt_location")
    require(isinstance(adapter, dict) and adapter.get("program") == LOCATION_GATE and adapter.get("body_unchanged") is True and adapter.get("restored") is True and adapter.get("sha256") == digest(ROOT / LOCATION_GATE), "The path-bound historical observer needs a byte-preserving location record")
    recorded = adapter.get("recorded_inputs")
    registry = checked_json((ROOT / "tests/parity/remaining_corpus_source_contracts_5_0_6.json").read_text())
    require(adapter.get("origin") == str(ROOT) and isinstance(recorded, dict) and set(recorded) == source_receipt_inputs(registry) and
            all(sha256(checksum) and digest(ROOT / name) == checksum for name, checksum in recorded.items()), "Historical receipt inputs no longer match their complete recorded origin")
    if selected_test is not None:
        require(selected_test in lock["selected_tests"] and selected_test in executed, "Unknown or unexecuted delegated original test")


def origin_location(checkout):
    """Keep the old gate's recorded absolute paths without changing its body."""
    original = ROOT / LOCATION_GATE
    destination = checkout / LOCATION_GATE
    require(digest(original) == digest(destination), "The original location gate must be byte-identical to the checkpoint")
    receipt = checked_json(gzip.decompress((checkout / "docs/parity/remaining_corpus_source_execution_5_0_6.json.gz").read_bytes()).decode())
    inputs = receipt["input_hashes_after"]
    require(inputs == receipt["input_hashes_before"] and str(ROOT / "upstream.lock.json") in inputs, "The old receipt must name this retained input origin")
    registry = checked_json((checkout / "tests/parity/remaining_corpus_source_contracts_5_0_6.json").read_text())
    # This is the unchanged gate's exact source_inputs selection. Its complete
    # earlier whole-workspace hash map remains retained evidence, not current
    # C++ 8.2.0 source to compare with an infallible historical implementation.
    names = source_receipt_inputs(registry)
    verified = {}
    for name in sorted(names):
        source = ROOT / name
        checksum = inputs.get(str(source))
        require(sha256(checksum) and digest(source) == checksum and digest(checkout / name) == checksum,
                "An exact source-receipt input changed")
        verified[name] = checksum
    for name in (LOCATION_GATE, "docs/cpp_generator_parity_ledger.json", "docs/parity/remaining_corpus_source_execution_5_0_6.json.gz"):
        require(digest(ROOT / name) == digest(checkout / name), "The original receipt gate's support changed")
    saved = destination.read_bytes()
    mode = destination.stat().st_mode
    destination.unlink()
    destination.symlink_to(original)
    record = {"program": LOCATION_GATE, "origin": str(ROOT), "sha256": hashlib.sha256(saved).hexdigest(), "body_unchanged": True, "recorded_inputs": verified, "restored": False}
    return destination, saved, mode, record


def run_profile(checkout, evidence, specification, environment_include):
    preset = specification["preset"]
    build = checkout / ("build_native_current" if preset == "native" else "build_modules_native")
    evidence.mkdir()
    report = {"preset": preset, "selected_tests": specification["tests"], "commands": []}
    try:
        with (evidence / "build.log").open("w") as log:
            configure = ["cmake", "--preset", preset]
            if preset == "native":
                configure.append("-DCMAKE_PROJECT_TOP_LEVEL_INCLUDES=" + str(environment_include))
            for command in (configure, ["cmake", "--build", "--preset", preset, "--target", *specification["targets"]]):
                step = subprocess.run(command, cwd=checkout, stdout=log, stderr=subprocess.STDOUT)
                report["commands"].append({"argv": command, "exit_code": step.returncode})
                require(step.returncode == 0, "Historical configure/build failed; inspect its profile log")
                if command == configure:
                    name = "parity_executed_helper_validation" if preset == "native" else "module_parity_executed_helper_validation"
                    preflight = ["ctest", "--test-dir", str(build), "-R", "^" + name + "$", "--output-on-failure"]
                    checked = subprocess.run(preflight, cwd=checkout, stdout=log, stderr=subprocess.STDOUT)
                    report["registration_preflight"] = {"argv": preflight, "exit_code": checked.returncode}
                    require(checked.returncode == 0, "Historical registration preflight failed before compilation")
        report["binaries"] = {}
        for target in specification["targets"]:
            executable = build / ("modules" if target.startswith("teaql_module_") else "") / target
            report["binaries"][target] = {"sha256": digest(executable), "bytes": executable.stat().st_size}
        manifest = checked_json(subprocess.check_output(["ctest", "--test-dir", str(build), "--show-only=json-v1"], text=True))
        report["fixture_closure"] = fixture_closure(manifest, specification["tests"])
        (evidence / "selected_inventory.json").write_text(json.dumps({"tests": [row for row in manifest["tests"] if row["name"] in report["fixture_closure"]]}, indent=2) + "\n")
        selection = "^(" + "|".join(re.escape(name) for name in specification["tests"]) + ")$"
        command = ["ctest", "--test-dir", str(build), "-R", selection, "--parallel", "4", "--output-on-failure", "--output-junit", str(evidence / "results.xml")]
        with (evidence / "tests.log").open("w") as log:
            step = subprocess.run(command, cwd=checkout, stdout=log, stderr=subprocess.STDOUT)
        report["commands"].append({"argv": command, "exit_code": step.returncode})
        require(step.returncode == 0, "Historical checkpoint tests failed; inspect its profile log")
        report["executed_tests"] = validate_junit(evidence / "results.xml", report["fixture_closure"])
    finally:
        report["disposable_build_file_bytes"] = sum(path.stat().st_size for path in build.rglob("*") if path.is_file() and not path.is_symlink())
        if build.is_dir() and not build.is_symlink():
            shutil.rmtree(build)
        report["build_removed"] = not build.exists()
        (evidence / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    return report


def replay(evidence, lock):
    require(git(ROOT, "rev-parse", "0.1.0^{commit}") == CPP_COMMIT, "Historical C++ tag moved")
    references = [ROOT / lock[kind]["reference"] for kind in ("runtime", "generator")]
    for kind, reference in zip(("runtime", "generator"), references):
        require(git(reference, "rev-parse", "HEAD") == lock[kind]["commit"] and not git(reference, "status", "--porcelain"), "A clean exact historical reference is required")
    require(digest(ROOT / "toolchains.lock.json") == lock["toolchains_lock_sha256"], "Use the historical checkpoint's locked local tools")
    for variable in ("CC", "CXX"):
        executable = os.environ.get(variable)
        require(executable and Path(executable).is_file() and Path(executable).resolve().is_relative_to((ROOT / ".tools/toolchains").resolve()), "Activate the pinned toolchain before replay")
    evidence.mkdir(parents=True, exist_ok=True)
    require(not (evidence / "report.json").exists(), "Preserve earlier replay receipts; use an empty owned evidence destination")
    owned = Path(tempfile.mkdtemp(prefix="teaql_cpp_historical_inmemory_"))
    checkout = owned / "checkpoint"
    report = {"schema": "teaql.cpp.historical_inmemory_receipt.v2", "status": "running", "exit_code": 1, "scope": lock["scope"], "cpp_commit": CPP_COMMIT, "runtime_commit": RUST_COMMIT,
              "lock_sha256": digest(LOCK), "runner_sha256": digest(Path(__file__)), "selected_tests": lock["selected_tests"], "profiles": [], "owned_directory": str(owned)}
    attached = False
    links = {}
    adapter = None
    environment_include = owned / "original_native_environment.cmake"
    started = time.monotonic()
    code = 1
    try:
        with (evidence / "checkout.log").open("w") as log:
            subprocess.run(["git", "-C", str(ROOT), "worktree", "add", "--detach", str(checkout), CPP_COMMIT], stdout=log, stderr=subprocess.STDOUT, check=True)
        attached = True
        require(git(checkout, "rev-parse", "HEAD") == CPP_COMMIT and not git(checkout, "status", "--porcelain"), "The original C++ worktree must start clean")
        links[checkout / ".tools"] = ROOT / ".tools"
        (checkout / ".reference").mkdir()
        for reference in references:
            links[checkout / ".reference" / reference.name] = reference
        for link, destination in links.items():
            link.symlink_to(destination, target_is_directory=True)
        require(digest(checkout / "toolchains.lock.json") == lock["toolchains_lock_sha256"], "Wrong checkpoint tools")
        names = git(checkout, "ls-files", "--", "teaql_memory", "teaql_async", "teaql_core", "teaql_data_service", "teaql_sql", "teaql_runtime", "teaql_provider_sqlite").splitlines()
        report["source_hashes"] = {name: digest(checkout / name) for name in names if Path(name).suffix in (".cpp", ".hpp", ".cppm")}
        adapter = origin_location(checkout)
        report["source_receipt_location"] = adapter[3]
        registered = checked_json(gzip.decompress((checkout / "docs/parity/executed_helper_validation_registered_5_0_6.json.gz").read_bytes()).decode())
        working_directory = str(ROOT / "build_native_current")
        commands = []
        for binding in registered["bindings"]:
            observed = next(item["value"] for item in binding["properties"] if item["name"] == "WORKING_DIRECTORY")
            require(observed == working_directory, "The historical native registration environment changed")
            commands.append(f'set_tests_properties({binding["test"]} PROPERTIES WORKING_DIRECTORY [==[{working_directory}]==])')
        text = "function(teaql_original_native_environment)\n" + "\n".join(commands) + "\nendfunction()\ncmake_language(DEFER CALL teaql_original_native_environment)\n"
        environment_include.write_text(text)
        (evidence / "original_native_environment.cmake").write_text(text)
        report["native_registration_environment"] = {"include_file": str(environment_include), "sha256": digest(environment_include), "working_directory": working_directory, "tests": [binding["test"] for binding in registered["bindings"]], "scope": "Restore three original auxiliary caller working directories; runtime observer executables remain in their isolated builds"}
        for specification in lock["profiles"]:
            result = run_profile(checkout, evidence / specification["preset"], specification, environment_include)
            report["profiles"].append(result)
        report["executed_tests"] = sorted({name for profile in report["profiles"] for name in profile["executed_tests"]})
        code = 0
    except BaseException as failure:
        report["failure"] = str(failure)
        raise
    finally:
        if adapter is not None:
            path, saved, mode, disposition = adapter
            require(path.is_symlink() and path.resolve() == (ROOT / LOCATION_GATE).resolve(), "The owned observer location changed unexpectedly")
            path.unlink()
            path.write_bytes(saved)
            path.chmod(mode)
            disposition["restored"] = digest(path) == disposition["sha256"]
        report["disposable_source_file_bytes"] = sum(path.stat().st_size for path in owned.rglob("*") if path.is_file() and not path.is_symlink())
        if environment_include.is_file() and not environment_include.is_symlink():
            require(digest(environment_include) == report["native_registration_environment"]["sha256"], "The owned registration include changed unexpectedly")
            environment_include.unlink()
        for link, destination in links.items():
            if link.is_symlink() and link.resolve() == destination.resolve():
                link.unlink()
        directory = checkout / ".reference"
        if directory.is_dir() and not any(directory.iterdir()):
            directory.rmdir()
        report["production_worktree_unchanged"] = attached and not git(checkout, "status", "--porcelain", "--untracked-files=all")
        report["source_hashes_unchanged"] = attached and bool(report.get("source_hashes")) and all(digest(checkout / name) == checksum for name, checksum in report["source_hashes"].items())
        if not report["production_worktree_unchanged"] or not report["source_hashes_unchanged"]:
            code = 1
        if report["production_worktree_unchanged"]:
            subprocess.run(["git", "-C", str(ROOT), "worktree", "remove", str(checkout)], check=True)
        report["worktree_removed"] = not checkout.exists()
        if not any(owned.iterdir()):
            owned.rmdir()
        report["owned_directory_removed"] = not owned.exists()
        if not report["worktree_removed"] or not report["owned_directory_removed"]:
            code = 1
            report["retained_reason"] = "Inspect unexpected or uncommitted source before removing this owned worktree"
        report.update(exit_code=code, status="passed" if code == 0 else "failed", seconds=round(time.monotonic() - started, 2))
        (evidence / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    validate_report(report, lock)
    print(f"Historical C++ 0.1.0 / Rust 5.0.6: {len(report['executed_tests'])} original checks passed across both frontends")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--record-directory", type=Path, required=True)
    parser.add_argument("--check-test")
    parser.add_argument("--reuse-checked", action="store_true")
    arguments = parser.parse_args()
    lock = validate_lock(checked_json(LOCK.read_text()))
    evidence = arguments.record_directory.resolve()
    if arguments.check_test:
        validate_report(checked_json((evidence / "report.json").read_text()), lock, arguments.check_test)
        print("Verified historical checkpoint outcome: " + arguments.check_test)
        return 0
    if arguments.reuse_checked and (evidence / "report.json").exists():
        validate_report(checked_json((evidence / "report.json").read_text()), lock)
        print("Validated cached immutable C++ 0.1.0 historical execution; no active 8.2.0 acceptance is implied")
        return 0
    return replay(evidence, lock)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ContractError, OSError, subprocess.SubprocessError, ET.ParseError) as failure:
        print("Historical in-memory replay rejected: " + str(failure), file=sys.stderr)
        raise SystemExit(1)
