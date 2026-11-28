"""Strict consumption of complete historical entity-runtime execution evidence."""
import gzip
import hashlib
from pathlib import Path
import re
import tempfile
import xml.etree.ElementTree as ET

import historical_entity_runtime as original
from historical_logging_contract import validate_executed_commands

ROOT = original.ROOT
ContractError = original.ContractError
require = original.require
INITIAL_CONSUMER = ROOT / "measurements/migration/2026_11_23_rust_8_2_0/historical_entity_runtime_consumer_v1.py.gz"
INITIAL_CONSUMER_SHA256 = "1bf8d8b8569a26b4e3eda4d719d5652e9a915d962594a159e7baaca703558559"


def validate_observer_outputs(contents, specification):
    cases = list(ET.fromstring(contents).iter("testcase"))
    names = [case.get("name") for case in cases]
    require(len(names) == len(set(names)) and sorted(names) == specification["fixture_closure"]
            and all(case.find("error") is None and case.find("failure") is None
                    and case.find("skipped") is None and case.get("status") in (None, "run") for case in cases),
            "Every complete original fixture must execute successfully")
    labels = ["Identity graph and mutation ledger", "entity_runtime_model 5.0.6", "Rust 5.0.6 dynamic ledger",
              "JSON graph views", "Consuming loaded view", "Entity runtime equality",
              "Dynamic entity-state diagnostics"]
    by_name = {case.get("name"): case for case in cases}
    module = specification["preset"] == "modules_native"
    for row, label in zip(original.contracts(), labels):
        name = ("module_" if module else "") + row["native_test"]
        expected = f"{label} parity: {row['count']}/{row['count']} observations match"
        require(by_name[name].findtext("system-out", "").split("\n").count(expected) == 1,
                "The complete raw observation count is absent: " + name)
    return sorted(names)


def validate_evidence(report, lock, directory, selected_test=None):
    directory = Path(directory).resolve()
    original.validate_report(report, lock, directory, selected_test)
    require(hashlib.sha256(gzip.decompress(INITIAL_CONSUMER.read_bytes())).hexdigest() == INITIAL_CONSUMER_SHA256,
            "The initial consumer source must remain unchanged")
    require(report.get("consumer_sha256") in {INITIAL_CONSUMER_SHA256, original.digest(Path(__file__))},
            "Historical consumer source differs")
    owned = Path(report.get("owned_directory", ""))
    require(owned.is_absolute() and owned.parent == Path(tempfile.gettempdir())
            and re.fullmatch("teaql_cpp_historical_entity_runtime_[a-zA-Z0-9_]+", owned.name)
            and not owned.exists(), "Owned historical outputs must be removed")
    adapters = report.get("location_adapters")
    require(type(adapters) is dict and set(adapters) == set(original.LOCATION_SCRIPTS)
            and all(row.get("restored") is True and row.get("sha256") == original.digest(ROOT / name)
                    for name, row in adapters.items()), "Original location adapters must preserve and restore their bodies")
    reads = report.get("audited_input_sha256")
    require(type(reads) is dict and set(original.LOCATION_SCRIPTS) <= set(reads)
            and all(original.digest(ROOT / name) == checksum for name, checksum in reads.items()),
            "Every origin-bound source read must remain bound to its original input")
    require(original.strict_json(gzip.decompress((directory / "source_reads.json.gz").read_bytes()).decode()) == reads,
            "The complete retained source-read map differs")
    for record, specification in zip(report["profiles"], lock["profiles"]):
        evidence = directory / specification["preset"]
        build = owned / "checkpoint" / ("build_modules_native" if specification["preset"] == "modules_native"
                                       else "build_native_current")
        selection = "^(" + "|".join(re.escape(name) for name in specification["tests"]) + ")$"
        require(record["commands"][2].get("argv") == ["ctest", "--test-dir", str(build), "-R", selection,
                "--parallel", "4", "--output-on-failure", "--output-junit", str(evidence / "results.xml")],
                "The exact original CTest selection and destination must remain bound")
        prebuild = evidence / "prebuild_inventory.json.gz"
        require(original.digest(prebuild) == record.get("prebuild_inventory_sha256"),
                "The original pre-build inventory differs")
        preflight = original.strict_json(gzip.decompress(prebuild.read_bytes()).decode())
        require(original.helper.fixture_closure(preflight, specification["tests"]) == specification["fixture_closure"],
                "The original fixture closure must remain unchanged before and after linking")
        inventory = original.strict_json(gzip.decompress((evidence / "complete_inventory.json.gz").read_bytes()).decode())
        tests = {row["name"]: row for row in inventory["tests"]}
        validate_observer_outputs((evidence / "results.xml").read_bytes(), specification)
        for name in specification["fixture_closure"]:
            command = tests[name].get("command", [])
            require(bool(command), "Every original CTest command is required")
            program = command[1] if Path(command[0]).name.startswith("python") else command[0]
            if program == "-B":
                require(len(command) > 2, "The Python bytecode flag requires an actual script")
                program = command[2]
            resolved = Path(program).resolve()
            require(Path(program).is_absolute() and (resolved.is_relative_to(owned / "checkpoint") or
                    resolved in {ROOT / name for name in original.LOCATION_SCRIPTS}),
                    "Historical commands must execute the original program or a qualified byte-identical location adapter")
        command_log = evidence / "original_LastTest.log"
        require(original.digest(command_log) == record.get("executed_command_log_sha256"), "Original executed command log differs")
        validate_executed_commands(command_log.read_text(), [tests[name]["command"] for name in specification["fixture_closure"]])
        require(type(record.get("disposable_build_file_bytes")) is int and record["disposable_build_file_bytes"] > 0,
                "Original build cleanup needs an actual size")
    return {"native_checks": 10, "module_checks": 10, "observations_per_frontend": 4226,
            "current_runtime_acceptance": False}
