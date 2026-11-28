#!/usr/bin/env python3
"""Qualify complete historical routes while preserving every unrelated CTest row."""
import argparse
import copy
import gzip
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

from historical_entity_runtime import ROOT, ContractError, require
from current_logging_registration import normalize, properties, retained
from stream_capture_decision_contract import same, strict_json

CONTRACT = ROOT / "docs/parity/v8_2_0/historical_entity_runtime_routing_contracts.json"
CONTRACT_SHA256 = "1564104334e87418886f23d69dc10a0bb40fe312fe88b454dab9059e84065908"
PROGRAM = ROOT / "tests/migration_8_2_0/historical_entity_runtime.py"
FIXTURE = "historical_entity_runtime_5_0_6"
SETUP = "historical_5_0_6_entity_runtime_checkpoint"
LABELS = {"historical_5_0_6", "historical_native64", "entity_runtime"}
PREFIX = "migration_8_2_0_historical_entity_runtime_"


def load_contract(path=CONTRACT):
    path = Path(path)
    data = path.read_bytes()
    require(path.resolve() == CONTRACT.resolve() and hashlib.sha256(data).hexdigest() == CONTRACT_SHA256,
            "Use the exact qualified entity-runtime routing contract")
    return strict_json(data.decode())


def validate_registration(document, build, profile, evidence, contract=None):
    canonical = load_contract()
    require(contract is None or same(contract, canonical), "The complete routing contract cannot change")
    require(profile in canonical["profiles"], "An explicit qualified frontend is required")
    specification = canonical["profiles"][profile]
    path = ROOT / specification["before_inventory"]
    require(hashlib.sha256(path.read_bytes()).hexdigest() == specification["before_sha256"],
            "The complete preceding registry differs")
    before_document = strict_json(gzip.decompress(path.read_bytes()).decode())
    before = {row["name"]: row for row in before_document["tests"]}
    rows = document.get("tests") if type(document) is dict else None
    require(type(rows) is list and all(type(row) is dict and type(row.get("name")) is str for row in rows),
            "A complete actual CTest registry is required")
    tests = {row["name"]: row for row in rows}
    require(len(tests) == len(rows), "CTest names must be unique")
    additions = {SETUP} | {PREFIX + mode + "_" + kind for mode in ["ordinary", "optimized"]
                           for kind in ["registration", "controls"]}
    require(set(before) | additions <= set(tests), "Every preceding check and qualified route must remain")
    setup = tests[SETUP]
    command = setup.get("command", [])
    require(bool(command) and Path(command[0]).resolve() == Path(sys.executable).resolve(),
            "Use the configured Python interpreter")
    python = command[0]
    base = [python, "-B", str(PROGRAM), "--record-directory", str(Path(evidence).resolve())]
    require(command == base + ["--check-test", "entity_runtime_rust_parity"],
            "The original fixture consumes a complete receipt without compilation")
    props = properties(setup)
    require(LABELS | {"checked_receipt"} == set(props.get("LABELS", []))
            and props.get("RUN_SERIAL") is True and props.get("TIMEOUT") == 60
            and not props.get("FIXTURES_REQUIRED") and props.get("FIXTURES_SETUP") == [FIXTURE]
            and not props.get("DISABLED") and "SKIP_RETURN_CODE" not in props,
            "The historical fixture must execute once without skipping or borrowing another source domain")
    owners = {name for name, row in tests.items() if FIXTURE in properties(row).get("FIXTURES_SETUP", [])}
    require(owners == {SETUP}, "The complete historical receipt has one unique fixture owner")
    names = canonical["native"] + (canonical["module"] if profile == "modules_native" else [])
    for name in names:
        row = tests[name]
        props = properties(row)
        require(row.get("command") == base + ["--check-test", name]
                and props.get("FIXTURES_REQUIRED") == [FIXTURE]
                and set(props.get("LABELS", [])) == LABELS
                and set(props.get("DEPENDS", [])) <= {SETUP} and not props.get("FIXTURES_SETUP")
                and props.get("TIMEOUT") == 60 and props.get("ENVIRONMENT") == ["TEAQL_LOG_ENDPOINT=off"]
                and not props.get("DISABLED") and "SKIP_RETURN_CODE" not in props,
                "Historical comparisons require the complete original receipt: " + name)
    consumers = {name for name, row in tests.items() if FIXTURE in properties(row).get("FIXTURES_REQUIRED", [])}
    controls = {PREFIX + mode + "_controls" for mode in ["ordinary", "optimized"]}
    require(consumers == set(names) | controls, "No unrelated check may consume this historical receipt")
    callers = {name for name, row in tests.items() if str(PROGRAM) in row.get("command", [])}
    require(callers == set(names) | {SETUP}, "No independent current check may execute the historical consumer")
    units = canonical["current_shared_units"]
    if profile == "modules_native":
        units = ["module_" + name for name in units]
    for name in units:
        props = properties(tests[name])
        require(tests[name].get("command", [])[-1:] == ["--self-test"]
                and not props.get("FIXTURES_REQUIRED")
                and not LABELS.intersection(props.get("LABELS", [])),
                "Shared unit checks must execute independent current binaries: " + name)
    if any(row.get('name') == 'historical_5_0_6_query_checkpoint' for row in document.get('tests', [])):
        from historical_query_active_routing import restore_parent_inventory as restore_query_parent
        document = restore_query_parent(document, build, profile)
    if any(row.get("name") == "historical_5_0_6_mutation_values_checkpoint" for row in document.get("tests", [])):
        from historical_mutation_values_registration import restore_parent_inventory
        document = restore_parent_inventory(document, build, profile)
    tests = {row["name"]: row for row in document["tests"]}
    before_build = ROOT / specification["build_directory"]
    from historical_mutation_values_registration import row_normalizer
    before_normalize = row_normalizer(before_build, python)
    actual_normalize = row_normalizer(build, python)
    protected = set(before) - set(names)
    unavailable = 0
    for name in sorted(protected):
        expected = before_normalize(before[name])
        actual = actual_normalize(tests[name])
        if "command" not in expected:
            # An unbuilt, unrelated executable has no CTest command to freeze.
            # Keep all of its actual properties; do not claim its execution.
            actual.pop("command", None)
            unavailable += 1
        require(same(actual, expected), "An unrelated current/shared registration changed: " + name)
    return {"profile": profile, "delegated_checks": len(names), "protected_rows": len(protected),
            "unbuilt_protected_rows_without_command_evidence": unavailable, "current_shared_units": len(units)}


def rejects(callback):
    try:
        callback()
    except (ContractError, ValueError, TypeError, KeyError, OSError):
        return
    raise ContractError("A corrupt entity-runtime registration was admitted")


def controls(document, build, profile, evidence):
    names = load_contract()["native"]
    delegated = names[0]
    corruptions = []
    for kind in ["missing", "duplicate", "wrong_command", "old_fixture", "wrong_label", "skip",
                 "disabled", "wrong_timeout", "missing_owner", "duplicate_owner", "owner_not_serial",
                 "owner_skips", "extra_consumer", "changed_guard", "changed_unit", "unknown_test",
                 "new_consumer", "new_owner", "new_caller_without_fixture"]:
        value = copy.deepcopy(document)
        tests = {row["name"]: row for row in value["tests"]}
        row = tests[delegated]

        def prop(record, name, item):
            entry = next((entry for entry in record["properties"] if entry["name"] == name), None)
            if entry is None:
                record["properties"].append({"name": name, "value": item})
            else:
                entry["value"] = item

        if kind == "missing":
            value["tests"].remove(row)
        elif kind == "duplicate":
            value["tests"].append(copy.deepcopy(row))
        elif kind == "wrong_command":
            row["command"].append("--invented")
        elif kind == "old_fixture":
            prop(row, "FIXTURES_REQUIRED", ["entity_runtime_driver_source"])
        elif kind == "wrong_label":
            prop(row, "LABELS", ["migration_8_2_0"])
        elif kind == "skip":
            prop(row, "SKIP_RETURN_CODE", 0)
        elif kind == "disabled":
            prop(row, "DISABLED", True)
        elif kind == "wrong_timeout":
            prop(row, "TIMEOUT", 1)
        elif kind == "missing_owner":
            value["tests"].remove(tests[SETUP])
        elif kind == "duplicate_owner":
            prop(tests["json_graph_views_context_contracts"], "FIXTURES_SETUP", [FIXTURE])
        elif kind == "owner_not_serial":
            prop(tests[SETUP], "RUN_SERIAL", False)
        elif kind == "owner_skips":
            prop(tests[SETUP], "SKIP_RETURN_CODE", 0)
        elif kind == "extra_consumer":
            prop(tests["entity_runtime_contracts"], "FIXTURES_REQUIRED", [FIXTURE])
        elif kind == "changed_guard":
            tests["parity_entity_runtime_driver_contracts"]["command"].append("--invented")
        elif kind == "changed_unit":
            unit = ("module_" if profile == "modules_native" else "") + "loaded_view_move_context_contracts"
            tests[unit]["command"] = list(row["command"])
        elif kind == "unknown_test":
            new = copy.deepcopy(row)
            new["name"] = "unqualified_historical_entity_runtime"
            value["tests"].append(new)
        elif kind in {"new_consumer", "new_owner", "new_caller_without_fixture"}:
            new = {"name": "migration_8_2_0_unqualified_historical_peer",
                   "command": [sys.executable, "-c", "pass"], "properties": []}
            if kind == "new_caller_without_fixture":
                new["command"] = list(row["command"])
            else:
                prop(new, "FIXTURES_REQUIRED" if kind == "new_consumer" else "FIXTURES_SETUP", [FIXTURE])
            value["tests"].append(new)
        corruptions.append(value)
    spec = importlib.util.spec_from_file_location("historical_entity_runtime_registration_imported", Path(__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    for module in [sys.modules[__name__], imported]:
        module.validate_registration(document, build, profile, evidence)
        extended = copy.deepcopy(document)
        extended["tests"].append({"name": "migration_8_2_0_independent_current_positive",
                                  "command": [sys.executable, "-c", "pass"],
                                  "properties": [{"name": "LABELS", "value": ["migration_8_2_0", "core"]}]})
        module.validate_registration(extended, build, profile, evidence)
        for value in corruptions:
            rejects(lambda: module.validate_registration(value, build, profile, evidence))
        rejects(lambda: module.validate_registration(document, build, "invented", evidence))
        rejects(lambda: module.validate_registration(document, build, profile, evidence, {}))
    with tempfile.TemporaryDirectory(prefix="teaql_historical_entity_runtime_registration_") as directory:
        owned = Path(directory)
        marker = owned / "queried"
        fake = owned / "ctest"
        fake.write_text("#!/usr/bin/env python3\nfrom pathlib import Path\nPath(" + repr(str(marker))
                        + ").write_text('called')\nraise SystemExit(1)\n")
        fake.chmod(0o700)
        env = dict(os.environ)
        env["PATH"] = str(owned) + os.pathsep + env.get("PATH", "")
        bad = owned / "bad.json"
        bad.write_text("{}")
        flags = ["-O"] if sys.flags.optimize else []
        command = [sys.executable, *flags, str(Path(__file__)), "--build-dir", str(build), "--profile", profile,
                   "--record-directory", str(evidence)]
        for arguments in [["--contracts", str(bad)], ["--profile", "invented"], ["--build-dir", str(owned / "missing")]]:
            step = subprocess.run(command + arguments, env=env, capture_output=True, text=True)
            require(step.returncode != 0 and not marker.exists(), "Invalid CLI input queried CTest")
        probe = owned / "fixture_probe"
        probe.mkdir()
        invalid = owned / "invalid_receipt"
        invalid.mkdir()
        (invalid / "report.json").write_text("{}")
        ran = owned / "consumer_ran"

        def quote(value):
            delimiter = "="
            while "]" + delimiter + "]" in str(value):
                delimiter += "="
            return "[" + delimiter + "[" + str(value) + "]" + delimiter + "]"

        setup = [sys.executable, *flags, str(PROGRAM), "--record-directory", str(invalid), "--check-test", delegated]
        consumer = [sys.executable, "-c", "__import__('pathlib').Path(" + repr(str(ran)) + ").write_text('ran')"]
        (probe / "CTestTestfile.cmake").write_text(
            "add_test(rejected_receipt " + " ".join(map(quote, setup)) + ")\n"
            + "set_tests_properties(rejected_receipt PROPERTIES FIXTURES_SETUP " + FIXTURE + ")\n"
            + "add_test(protected_consumer " + " ".join(map(quote, consumer)) + ")\n"
            + "set_tests_properties(protected_consumer PROPERTIES FIXTURES_REQUIRED " + FIXTURE + ")\n")
        junit = probe / "results.xml"
        step = subprocess.run(["ctest", "--test-dir", str(probe), "--output-junit", str(junit)], capture_output=True, text=True)
        cases = {row.get("name"): row for row in ET.fromstring(junit.read_bytes()).iter("testcase")}
        require(step.returncode != 0 and set(cases) == {"rejected_receipt", "protected_consumer"}
                and cases["rejected_receipt"].find("failure") is not None
                and cases["protected_consumer"].find("skipped") is not None and not ran.exists(),
                "A rejected original receipt must block actual CTest consumers")
    require(not owned.exists(), "Owned control outputs remain")
    return {"registration_corruptions": len(corruptions), "direct_and_imported_helpers": True,
            "invalid_cli_before_ctest": 3, "fixture_failure_blocks_consumer": True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--profile", choices=["native", "modules_native"], required=True)
    parser.add_argument("--record-directory", type=Path, required=True)
    parser.add_argument("--contracts", type=Path, default=CONTRACT)
    parser.add_argument("--controls", action="store_true")
    args = parser.parse_args()
    contract = load_contract(args.contracts)
    require(args.build_dir.is_dir() and (args.build_dir / "CTestTestfile.cmake").is_file(),
            "Use an existing configured CTest build")
    document = strict_json(subprocess.check_output(
        ["ctest", "--test-dir", str(args.build_dir), "--show-only=json-v1"], text=True))
    result = validate_registration(document, args.build_dir, args.profile, args.record_directory, contract)
    if args.controls:
        result.update(controls(document, args.build_dir, args.profile, args.record_directory))
    print(json.dumps({**result, "optimized": sys.flags.optimize}))


if __name__ == "__main__":
    main()
