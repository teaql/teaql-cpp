"""Strict consumption of immutable logging execution evidence, without builds."""
import gzip
from collections import Counter
from pathlib import Path
import re
import shlex
import tempfile
import xml.etree.ElementTree as ET

import historical_logging as original

ROOT = original.ROOT
LOCK = original.LOCK
ContractError = original.ContractError
require = original.require


def validate_executed_commands(contents, commands):
    require(type(contents) is str and type(commands) is list and bool(commands)
            and all(type(command) is list and command
                    and all(type(argument) is str for argument in command) for command in commands),
            "Complete original commands are required")
    actual = [shlex.split(line.removeprefix("Command: ")) for line in contents.split("\n")
              if line.startswith("Command: ")]
    require(Counter(tuple(command) for command in actual) == Counter(tuple(command) for command in commands),
            "The executed original command log must match the complete linked CTest registry")


def validate_observer_outputs(contents, specification):
    cases = list(ET.fromstring(contents).iter("testcase"))
    names = [case.get("name") for case in cases]
    require(len(names) == len(set(names)) and sorted(names) == specification["fixture_closure"]
            and all(case.find("error") is None and case.find("failure") is None
                    and case.find("skipped") is None and case.get("status") in (None, "run") for case in cases),
            "The complete original logging fixture closure must pass without skips or errors")
    expected_lines = {
        "log_manager_rust_parity": "Log manager parity: 94/94 observations match",
        "log_formatter_rust_parity": "Log formatter parity: 927/927 outputs match; 0 target-width inputs reject before formatting",
        "audit_event_rust_parity": "Audit events and privacy parity: 1427/1427 outputs match; 0 target-width inputs reject before execution",
        "logging_cli_source_rust_parity": "Verified original logging sources: 94 log-manager and 1,427 audit-event outcomes / fresh C++ results",
    }
    for case in cases:
        canonical = case.get("name").removeprefix("module_")
        if canonical in expected_lines:
            require(case.findtext("system-out", "").split("\n").count(expected_lines[canonical]) == 1,
                    "The complete original observation count is absent: "+case.get("name"))
    return sorted(names)


def validate_evidence(report, lock, directory, selected_test=None):
    directory = Path(directory).resolve()
    original.validate_report(report, lock, directory, selected_test)
    require(report.get("consumer_sha256") == original.digest(Path(__file__)),
            "The exact qualified historical evidence consumer is required")
    require(report.get("whole_stage_complete") is False and report.get("nested_repositories_absent") is True,
            "Historical execution cannot claim stage completion or hide nested source")
    owned = Path(report.get("owned_directory", ""))
    require(owned.is_absolute() and owned.parent == Path(tempfile.gettempdir())
            and re.fullmatch("teaql_cpp_historical_logging_[a-zA-Z0-9_]+", owned.name)
            and not owned.exists() and not (owned/"checkpoint").exists(),
            "The original task-owned source/output directory must be removed")
    for record, specification in zip(report["profiles"], lock["profiles"]):
        profile = specification["preset"]
        evidence = directory/profile
        build = owned/"checkpoint"/("build_native_current" if profile == "native" else "build_modules_native")
        selection = "^("+"|".join(re.escape(name) for name in specification["tests"])+")$"
        expected_command = ["ctest", "--test-dir", str(build), "-R", selection,
                            "--parallel", "4", "--output-on-failure", "--output-junit", str(evidence/"results.xml")]
        require(record["commands"][2].get("argv") == expected_command,
                "The exact original CTest selection and output destination must be retained")
        validate_observer_outputs((evidence/"results.xml").read_bytes(), specification)
        inventory = original.checked_json(gzip.decompress((evidence/"complete_inventory.json.gz").read_bytes()).decode())
        rows = {row["name"]: row for row in inventory["tests"]}
        prebuild = evidence/"prebuild_inventory.json.gz"
        require(original.digest(prebuild) == record.get("prebuild_inventory_sha256"),
                "The original pre-build fixture inventory must remain distinct")
        preflight = original.checked_json(gzip.decompress(prebuild.read_bytes()).decode())
        require(original.fixture_closure(preflight, specification["tests"]) == specification["fixture_closure"],
                "Original fixture dependencies cannot change during linking")
        for name in specification["fixture_closure"]:
            command = rows[name].get("command", [])
            require(type(command) is list and bool(command), "Every historical check needs its original command")
            # Every retained source script or executable belongs to the isolated
            # checkpoint. The interpreter and immutable source-data arguments
            # can retain their recorded external environment identities.
            program = command[1] if command[0].endswith(("python3", "python3.10")) else command[0]
            if program == "-B":
                program = command[2]
            require(type(program) is str and Path(program).is_absolute()
                    and Path(program).resolve().is_relative_to(owned/"checkpoint"),
                    "A historical check must not execute the current 8.2.0 program")
        executed = evidence/"original_LastTest.log"
        require(original.digest(executed) == record.get("executed_command_log_sha256"),
                "The original executed command log differs")
        validate_executed_commands(executed.read_text(), [rows[name]["command"] for name in specification["fixture_closure"]])
        require(type(record.get("disposable_build_file_bytes")) is int
                and record["disposable_build_file_bytes"] > 0,
                "Disposed original build outputs need a measured lifecycle")
    return {"native_checks": len(original.NATIVE_CLOSURE), "module_checks": len(original.MODULE_CLOSURE),
            "log_manager_cases": 94, "audit_event_cases": 1427, "formatter_cases": 927,
            "current_runtime_acceptance": False}
