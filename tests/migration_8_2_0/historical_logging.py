#!/usr/bin/env python3
"""Execute unchanged 5.0.6 logging observers at the immutable C++ checkpoint."""
import argparse
import functools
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
from historical_inmemory import fixture_closure, validate_junit

ROOT = Path(__file__).resolve().parents[2]
LOCK = ROOT/"docs/parity/baselines/logging_v5_0_6_checkpoint.lock.json"
UTILITY = ROOT/"tests/migration_8_2_0/historical_inmemory.py"
CPP = "77652acb641c07a42546b4d90240b38bafd92e61"
RUST = "fe82a18982415f1746df9a2cf7c42f5e9abdc6d3"
GENERATOR = "45e1572c4956ca963410d8ea436ead3c8857087a"
PACKAGES = ["teaql_memory", "teaql_async", "teaql_core", "teaql_data_service",
            "teaql_sql", "teaql_runtime", "teaql_provider_sqlite"]
NATIVE_TARGETS = ["teaql_log_manager_tests", "teaql_log_formatter_tests", "teaql_log_manager_probe",
                  "teaql_log_formatter_probe", "teaql_audit_event_probe", "teaql_runtime_log_probe"]
NATIVE_TESTS = ["log_manager_contracts", "log_formatter_contracts", "log_manager_rust_parity",
    "log_formatter_rust_parity", "audit_event_rust_parity", "parity_logging_cli_source_contracts",
    "parity_logging_cli_source_controls", "logging_cli_source_rust_parity",
    "parity_profile_public_cli_source_controls", "parity_profile_case_admission"]
MODULE_TESTS = ["module_log_manager_contracts", "module_log_formatter_contracts",
               "module_log_manager_rust_parity", "module_log_formatter_rust_parity", "module_audit_event_rust_parity"]
NATIVE_CLOSURE = sorted(NATIVE_TESTS+["parity_profile_public_cli_source_contracts"])
MODULE_CLOSURE = sorted(MODULE_TESTS+["module_parity_logging_cli_source_contracts",
    "module_parity_profile_public_cli_source_contracts", "module_source_contract_bindings"])


def require(condition, message):
    if not condition:
        raise ContractError(message)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def git(directory, *arguments):
    return subprocess.check_output(["git", "-C", str(directory), *arguments], text=True).strip()


def profiles():
    return [{"preset": "native", "targets": NATIVE_TARGETS, "tests": NATIVE_TESTS, "fixture_closure": NATIVE_CLOSURE},
            {"preset": "modules_native", "targets": [x.replace("teaql_", "teaql_module_", 1) for x in NATIVE_TARGETS],
             "tests": MODULE_TESTS, "fixture_closure": MODULE_CLOSURE}]


def validate_lock(value):
    expected = {"schema": "teaql.cpp.historical_logging_replay.v1", "cpp": {"tag": "0.1.0", "commit": CPP},
        "runtime": {"version": "5.0.6", "reference": ".reference/teaql-rs", "commit": RUST},
        "generator": {"reference": ".reference/teaql_code_gen", "commit": GENERATOR},
        "toolchains_lock_sha256": digest(ROOT/"toolchains.lock.json"), "utility_sha256": digest(UTILITY),
        "profiles": profiles(),
        "scope": "Unchanged C++ 0.1.0 / Rust 5.0.6 LogManager, formatter, audit-event and complete logging CLI fixture execution. Separate from current 8.2.0 runtime acceptance and from full other-domain profile CLI execution."}
    require(type(value) is dict and value == expected, "The exact historical logging lock and complete selections are required")
    original = subprocess.check_output(["git", "show", CPP+":toolchains.lock.json"], cwd=ROOT)
    require(hashlib.sha256(original).hexdigest() == expected["toolchains_lock_sha256"], "Historical logging needs the original pinned tools")
    return value


@functools.lru_cache(maxsize=1)
def expected_sources():
    tree = subprocess.check_output(["git", "ls-tree", "-r", "-z", CPP, "--", *PACKAGES], cwd=ROOT)
    records = []
    for row in tree.split(b"\0"):
        if not row:
            continue
        properties, name = row.split(b"\t", 1)
        mode, kind, blob = properties.split()
        name = name.decode()
        if Path(name).suffix in {".cpp", ".hpp", ".cppm"}:
            require(kind == b"blob", "The original production input must be a Git blob")
            records.append((name, blob.decode()))
    request = "".join(blob+"\n" for _, blob in records).encode()
    data = subprocess.check_output(["git", "cat-file", "--batch"], input=request, cwd=ROOT)
    position = 0
    output = {}
    for name, blob in records:
        end = data.index(b"\n", position)
        actual, kind, count = data[position:end].split()
        require(actual.decode() == blob and kind == b"blob", "Original Git production object differs")
        position = end+1
        body = data[position:position+int(count)]
        position += int(count)
        require(data[position:position+1] == b"\n", "Malformed Git source-object boundary")
        position += 1
        output[name] = hashlib.sha256(body).hexdigest()
    require(position == len(data) and bool(output), "The complete original production source map is required")
    return output


def validate_profile(record, specification, evidence):
    require(type(record) is dict and record.get("preset") == specification["preset"]
            and record.get("selected_tests") == specification["tests"]
            and record.get("fixture_closure") == specification["fixture_closure"]
            and record.get("executed_tests") == specification["fixture_closure"]
            and record.get("build_removed") is True, "Historical frontend selection/execution/cleanup is incomplete")
    commands = record.get("commands")
    require(type(commands) is list and len(commands) == 3, "Original configure, build and test commands are required")
    require(commands[0].get("argv") == ["cmake", "--preset", specification["preset"]]
            and commands[1].get("argv") == ["cmake", "--build", "--preset", specification["preset"], "--target", *specification["targets"], "-j", "4"], "Historical commands must use the complete locked targets")
    for command in commands:
        require(type(command.get("exit_code")) is int and command["exit_code"] == 0
                and type(command.get("log")) is str and Path(command["log"]).name == command["log"]
                and digest(evidence/command["log"]) == command.get("log_sha256"), "A historical command or log identity differs")
    inventory_path = evidence/"complete_inventory.json.gz"
    require(digest(inventory_path) == record.get("inventory_sha256"), "Historical registration inventory differs")
    inventory = checked_json(gzip.decompress(inventory_path.read_bytes()).decode())
    require(fixture_closure(inventory, specification["tests"]) == specification["fixture_closure"], "Keep the complete actual original fixture closure")
    junit = evidence/"results.xml"
    require(digest(junit) == record.get("junit_sha256") and validate_junit(junit, specification["fixture_closure"]) == record["executed_tests"], "Historical JUnit or fixture execution differs")
    binaries = record.get("binaries")
    require(type(binaries) is dict and set(binaries) == set(specification["targets"])
            and all(type(v) is dict and set(v) == {"sha256", "bytes"}
                    and type(v["bytes"]) is int and v["bytes"] > 0
                    and re.fullmatch("[0-9a-f]{64}", v["sha256"]) for v in binaries.values()), "Every executed historical binary needs its identity")


def validate_report(report, lock, evidence, selected_test=None):
    require(type(report) is dict and report.get("schema") == "teaql.cpp.historical_logging_receipt.v1"
            and report.get("status") == "passed" and type(report.get("exit_code")) is int and report["exit_code"] == 0,
            "Historical logging is not successfully complete")
    require(report.get("cpp_commit") == CPP and report.get("runtime_commit") == RUST
            and report.get("lock_sha256") == digest(LOCK) and report.get("runner_sha256") == digest(Path(__file__))
            and report.get("utility_sha256") == digest(UTILITY), "Historical source/runner identities differ")
    require(report.get("production_source_sha256") == expected_sources(), "The original complete production source inventory differs")
    require(all(report.get(key) is True for key in ["production_sources_unchanged", "checkpoint_clean",
            "worktree_removed", "owned_directory_removed"]), "Original integrity and owned cleanup must be proven")
    rows = report.get("profiles")
    require(type(rows) is list and len(rows) == 2, "Both historical frontends must execute")
    for row, specification in zip(rows, lock["profiles"]):
        validate_profile(row, specification, evidence/specification["preset"])
    complete = sorted(NATIVE_CLOSURE+MODULE_CLOSURE)
    require(report.get("executed_tests") == complete, "The complete original logging surface is required")
    if selected_test is not None:
        require(selected_test in complete, "Unknown or unexecuted historical logging test")
    return report


def execute_frontend(checkout, evidence, specification):
    evidence.mkdir()
    build = checkout/("build_native_current" if specification["preset"] == "native" else "build_modules_native")
    report = {"preset": specification["preset"], "selected_tests": specification["tests"], "commands": []}
    def run(argv, name):
        log = evidence/name
        with log.open("w") as output:
            step = subprocess.run(argv, cwd=checkout, stdout=output, stderr=subprocess.STDOUT)
        report["commands"].append({"argv": argv, "exit_code": step.returncode, "log": name, "log_sha256": digest(log)})
        require(step.returncode == 0, "Original logging command failed; inspect "+str(log))
    try:
        run(["cmake", "--preset", specification["preset"]], "configure.log")
        inventory = subprocess.check_output(["ctest", "--test-dir", str(build), "--show-only=json-v1"], text=True)
        value = checked_json(inventory)
        report["fixture_closure"] = fixture_closure(value, specification["tests"])
        require(report["fixture_closure"] == specification["fixture_closure"], "The preflight-locked fixture closure changed")
        manifest = evidence/"prebuild_inventory.json.gz"
        manifest.write_bytes(gzip.compress(inventory.encode(), mtime=0))
        report["prebuild_inventory_sha256"] = digest(manifest)
        run(["cmake", "--build", "--preset", specification["preset"], "--target", *specification["targets"], "-j", "4"], "build.log")
        # CTest omits commands for executable targets that do not exist yet.
        # Bind the complete command registry only after successful linking.
        inventory = subprocess.check_output(["ctest", "--test-dir", str(build), "--show-only=json-v1"], text=True)
        value = checked_json(inventory)
        require(fixture_closure(value, specification["tests"]) == specification["fixture_closure"],
                "The post-build original fixture closure changed")
        tests = {row["name"]: row for row in value["tests"]}
        require(all(tests[name].get("command") for name in specification["fixture_closure"]),
                "All original executable commands must exist after successful linking")
        manifest = evidence/"complete_inventory.json.gz"
        manifest.write_bytes(gzip.compress(inventory.encode(), mtime=0))
        report["inventory_sha256"] = digest(manifest)
        report["binaries"] = {}
        for target in specification["targets"]:
            binary = build/("modules" if target.startswith("teaql_module_") else "")/target
            report["binaries"][target] = {"sha256": digest(binary), "bytes": binary.stat().st_size}
        selection = "^("+"|".join(re.escape(name) for name in specification["tests"])+")$"
        run(["ctest", "--test-dir", str(build), "-R", selection, "--parallel", "4", "--output-on-failure", "--output-junit", str(evidence/"results.xml")], "tests.log")
        original_log = build/"Testing/Temporary/LastTest.log"
        require(original_log.is_file(), "The executed original command log is required")
        shutil.copyfile(original_log, evidence/"original_LastTest.log")
        report["executed_command_log_sha256"] = digest(evidence/"original_LastTest.log")
        report["executed_tests"] = validate_junit(evidence/"results.xml", specification["fixture_closure"])
        report["junit_sha256"] = digest(evidence/"results.xml")
    finally:
        report["disposable_build_file_bytes"] = sum(p.stat().st_size for p in build.rglob("*") if p.is_file() and not p.is_symlink())
        if build.is_dir() and not build.is_symlink():
            shutil.rmtree(build)
        report["build_removed"] = not build.exists()
        (evidence/"report.json").write_text(json.dumps(report, indent=2)+"\n")
    return report


def replay(evidence, lock):
    require(git(ROOT, "rev-parse", "0.1.0^{commit}") == CPP, "The original C++ tag moved")
    for key in ["runtime", "generator"]:
        reference = ROOT/lock[key]["reference"]
        require(git(reference, "rev-parse", "HEAD") == lock[key]["commit"] and not git(reference, "status", "--porcelain"), "The clean exact historical references are required")
    for variable in ["CC", "CXX"]:
        path = os.environ.get(variable)
        require(path and Path(path).is_file() and Path(path).resolve().is_relative_to((ROOT/".tools/toolchains").resolve()), "Activate the locked local tools before historical logging replay")
    require(shutil.disk_usage(ROOT).free > 10*1024**3, "Historical logging builds need available owned output space")
    require(not evidence.exists(), "Preserve the existing original logging execution")
    evidence.mkdir(parents=True)
    owned = Path(tempfile.mkdtemp(prefix="teaql_cpp_historical_logging_"))
    checkout = owned/"checkpoint"
    report = {"schema": "teaql.cpp.historical_logging_receipt.v1", "status": "running", "exit_code": 1,
        "cpp_commit": CPP, "runtime_commit": RUST, "lock_sha256": digest(LOCK), "runner_sha256": digest(Path(__file__)),
        "utility_sha256": digest(UTILITY),
        "consumer_sha256": digest(ROOT/"tests/migration_8_2_0/historical_logging_contract.py"),
        "production_source_sha256": expected_sources(), "profiles": [],
        "owned_directory": str(owned), "whole_stage_complete": False}
    links = {}
    attached = False
    started = time.monotonic()
    code = 1
    try:
        with (evidence/"checkout.log").open("w") as log:
            subprocess.run(["git", "worktree", "add", "--detach", str(checkout), CPP], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
        attached = True
        require(git(checkout, "rev-parse", "HEAD") == CPP and not git(checkout, "status", "--porcelain"), "The original checkpoint must start clean")
        require(all(digest(checkout/name) == value for name, value in report["production_source_sha256"].items()), "Original production sources differ before execution")
        links[checkout/".tools"] = ROOT/".tools"
        (checkout/".reference").mkdir()
        for key in ["runtime", "generator"]:
            destination = ROOT/lock[key]["reference"]
            links[checkout/".reference"/destination.name] = destination
        for link, destination in links.items():
            link.symlink_to(destination, target_is_directory=True)
        for specification in lock["profiles"]:
            report["profiles"].append(execute_frontend(checkout, evidence/specification["preset"], specification))
        report["executed_tests"] = sorted({name for row in report["profiles"] for name in row["executed_tests"]})
        code = 0
    except BaseException as error:
        report["error"] = str(error)
        raise
    finally:
        for link, destination in links.items():
            if link.is_symlink() and link.resolve() == destination.resolve():
                link.unlink()
        references = checkout/".reference"
        if references.is_dir() and not any(references.iterdir()):
            references.rmdir()
        report["production_sources_unchanged"] = attached and all(digest(checkout/name) == value for name, value in report["production_source_sha256"].items())
        report["checkpoint_clean"] = attached and not git(checkout, "status", "--porcelain", "--untracked-files=all")
        nested = [p for p in checkout.rglob(".git") if p != checkout/".git"] if attached else []
        report["nested_repositories_absent"] = not nested
        report["disposable_source_file_bytes"] = sum(p.stat().st_size for p in owned.rglob("*") if p.is_file() and not p.is_symlink())
        if report["production_sources_unchanged"] and report["checkpoint_clean"] and not nested:
            subprocess.run(["git", "worktree", "remove", str(checkout)], cwd=ROOT, check=True)
        report["worktree_removed"] = not checkout.exists()
        if owned.is_dir() and not any(owned.iterdir()):
            owned.rmdir()
        report["owned_directory_removed"] = not owned.exists()
        if not report["worktree_removed"] or not report["owned_directory_removed"]:
            code = 1
            report["retained_reason"] = "Inspect unexpected source/nested repositories before removing this owned worktree"
        report.update(status="passed" if code == 0 else "failed", exit_code=code, seconds=round(time.monotonic()-started, 2))
        (evidence/"report.json").write_text(json.dumps(report, indent=2)+"\n")
    validate_report(report, lock, evidence)
    from historical_logging_contract import validate_evidence
    validate_evidence(report, lock, evidence)
    print("Unchanged historical logging checks: 11 native + 8 module; original fixture closures preserved")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--record-directory", type=Path, required=True)
    parser.add_argument("--lock", type=Path, default=LOCK)
    parser.add_argument("--check-test")
    parser.add_argument("--reuse-checked", action="store_true")
    args = parser.parse_args()
    lock = validate_lock(checked_json(args.lock.read_text()))
    require(args.lock.resolve() == LOCK.resolve(), "The canonical historical logging lock path is required")
    if args.check_test is not None:
        require(args.check_test in NATIVE_CLOSURE+MODULE_CLOSURE, "Unknown original logging check")
    evidence = args.record_directory.resolve()
    if args.check_test is not None or (args.reuse_checked and (evidence/"report.json").exists()):
        from historical_logging_contract import validate_evidence
        validate_evidence(checked_json((evidence/"report.json").read_text()), lock, evidence, args.check_test)
        print("Validated immutable historical logging execution"+(": "+args.check_test if args.check_test else "; current 8.2.0 parity is separate"))
        return 0
    return replay(evidence, lock)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ContractError, OSError, ValueError, subprocess.SubprocessError, ET.ParseError) as error:
        raise SystemExit("Historical logging replay rejected: "+str(error)) from error
