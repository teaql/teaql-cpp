#!/usr/bin/env python3
"""Qualify dedicated historical routes and unchanged independent current checks."""
import argparse
import copy
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

from historical_logging_contract import ROOT, ContractError, require
from stream_capture_decision_contract import same, strict_json

CONTRACT = ROOT/"docs/parity/v8_2_0/historical_logging_routing_contracts.json"
CONTRACT_SHA256 = "2c32ca1d303c1950b18d884d32bf12954b2baa8509b9f07d7bc3e020dcb33af4"
PROGRAM = ROOT/"tests/migration_8_2_0/historical_logging_acceptance.py"
FIXTURE = "historical_logging_5_0_6"
SETUP = "historical_5_0_6_logging_checkpoint"
LABELS = {"historical_5_0_6", "historical_native64", "logging"}


def load_contract(path=CONTRACT):
    path = Path(path)
    data = path.read_bytes()
    require(path.resolve() == CONTRACT.resolve() and hashlib.sha256(data).hexdigest() == CONTRACT_SHA256,
            "The exact qualified logging routing contract is required")
    return strict_json(data.decode())


def properties(row):
    return {item["name"]: item["value"] for item in row.get("properties", [])}


def normalize(value, build, python):
    prefix = None
    source = str(ROOT)

    def visit(item):
        nonlocal prefix
        if type(item) is str:
            if item == python:
                return "@PYTHON@"
            if prefix is None:
                prefix = str(Path(build).resolve())
            return item.replace(prefix, "@BUILD@").replace(source, "@SOURCE@")
        if type(item) is list:
            return [visit(child) for child in item]
        if type(item) is dict:
            return {key: visit(child) for key, child in item.items()}
        return item

    return visit(value)


def retained(row, build, python):
    return normalize({key: row[key] for key in ["name", "command", "properties"] if key in row}, build, python)


def validate_registration(document, build, profile, evidence, contract=None):
    canonical = load_contract()
    require(contract is None or same(contract, canonical), "The complete routing contract cannot change")
    contract = canonical
    require(profile in ["native", "modules_native"], "An explicit current frontend is required")
    rows = document.get("tests") if type(document) is dict else None
    require(type(rows) is list and all(type(row) is dict and type(row.get("name")) is str for row in rows),
            "Complete CTest rows are required")
    tests = {row["name"]: row for row in rows}
    require(len(tests) == len(rows), "CTest names must be unique")
    names = contract["native"] + (contract["module"] if profile == "modules_native" else [])
    require(SETUP in tests, "The complete checked original needs a fixture owner")
    setup = tests[SETUP]
    command = setup.get("command", [])
    require(bool(command) and Path(command[0]).resolve() == Path(sys.executable).resolve(),
            "The configured Python interpreter is required")
    python = command[0]
    base = [python, "-B", str(PROGRAM), "--record-directory", str(Path(evidence).resolve())]
    require(command == base+["--check-test", "log_manager_contracts"],
            "CTest must consume complete checked evidence without starting a build")
    owners = sorted(name for name, row in tests.items() if FIXTURE in properties(row).get("FIXTURES_SETUP", []))
    require(owners == [SETUP], "Historical logging needs one unique fixture owner")
    require(LABELS <= set(properties(setup).get("LABELS", [])) and properties(setup).get("RUN_SERIAL") is True,
            "Historical fixture roles must be explicit")
    require(not properties(setup).get("FIXTURES_REQUIRED") and properties(setup).get("DISABLED") is not True
            and "SKIP_RETURN_CODE" not in properties(setup) and properties(setup).get("TIMEOUT") == 60,
            "The checked original fixture cannot skip or inherit another source domain")
    for name in names:
        require(name in tests, "A complete historical comparison lost its route: "+name)
        row = tests[name]
        props = properties(row)
        require(row.get("command") == base+["--check-test", name], "Wrong historical observer route: "+name)
        require(props.get("FIXTURES_REQUIRED") == [FIXTURE] and set(props.get("LABELS", [])) == LABELS
                and set(props.get("DEPENDS", [])) <= {SETUP} and not props.get("FIXTURES_SETUP")
                and props.get("TIMEOUT") == 60 and props.get("ENVIRONMENT") == ["TEAQL_LOG_ENDPOINT=off"]
                and props.get("DISABLED") is not True and "SKIP_RETURN_CODE" not in props,
                "Historical routes cannot inherit current guards or skip execution: "+name)
    require(not set(contract["obsolete_current_bridge_tests"]) & set(tests),
            "Old 94-case bootstrap bridges cannot claim current semantics")
    controls = {"migration_8_2_0_historical_logging_"+mode+"_controls" for mode in ["ordinary", "optimized"]}
    consumers = {name for name, row in tests.items() if FIXTURE in properties(row).get("FIXTURES_REQUIRED", [])}
    require(consumers == set(names)|controls, "An unqualified current check consumed historical logging evidence")
    if any(row.get('name') == 'historical_5_0_6_query_checkpoint' for row in document.get('tests', [])):
        from historical_query_active_routing import restore_parent_inventory as restore_query_parent
        document = restore_query_parent(document, build, profile)
    tests = {row["name"]: row for row in document["tests"]}
    specification = contract["profiles"][profile]
    entity_runtime_consumers = set()
    entity_runtime_setup = tests.get("historical_5_0_6_entity_runtime_checkpoint")
    if profile == "modules_native" and entity_runtime_setup is not None:
        # Admit only the separately qualified complete historical family. Its
        # validator preserves every preceding unrelated row, including ours.
        from current_entity_runtime_registration import load_contract as load_entity_contract
        from current_entity_runtime_registration import validate_registration as validate_entity_registration
        entity_command = entity_runtime_setup.get("command", [])
        require(len(entity_command) == 7, "The entity-runtime receipt route must be explicit")
        validate_entity_registration(document, build, profile, Path(entity_command[4]))
        entity_runtime_consumers = set(load_entity_contract()["module"])
    mutation_value_consumers = set()
    if "historical_5_0_6_mutation_values_checkpoint" in tests:
        from historical_mutation_values_registration import load_contract as load_mutation_contract
        from historical_mutation_values_registration import validate_registration as validate_mutation_registration
        mutation_command = tests["historical_5_0_6_mutation_values_checkpoint"].get("command", [])
        require(len(mutation_command) == 7, "An explicit mutation receipt route is required")
        validate_mutation_registration(document, build, profile, Path(mutation_command[4]))
        mutation_value_consumers = set(load_mutation_contract()["module"])
    for group, before in specification["fixture_consumers"].items():
        actual = sorted(name for name, row in tests.items() if group in properties(row).get("FIXTURES_REQUIRED", []))
        qualified = entity_runtime_consumers | mutation_value_consumers if group == "module_source_contract_bindings" else set()
        wanted = sorted(set(before)-set(names)-set(contract["obsolete_current_bridge_tests"])-qualified)
        require(actual == wanted, "Independent shared-fixture consumers changed: "+group)
    for name, wanted in {**specification["protected_rows"], **specification["current_rows"]}.items():
        require(name in tests and same(retained(tests[name], build, python), wanted),
                "A shared guard, non-logging consumer or current check changed: "+name)
    aliases = {"migration_8_2_0_log_formatter_retained_contracts": Path(build)/"teaql_log_formatter_tests"}
    if profile == "modules_native":
        aliases["module_migration_8_2_0_log_formatter_retained_contracts"] = Path(build)/"modules/teaql_module_log_formatter_tests"
    for name, executable in aliases.items():
        require(name in tests and tests[name].get("command") == [str(executable.resolve())],
                "Current formatter unit execution must remain independent: "+name)
        props = properties(tests[name])
        require("migration_8_2_0" in props.get("LABELS", [])
                and not {"historical_5_0_6", "historical_native64"}.intersection(props.get("LABELS", []))
                and not props.get("FIXTURES_REQUIRED"), "Current formatter units cannot become historical")
    return {"profile": profile, "delegated_checks": len(names),
            "current_checks": len(specification["current_rows"])+len(aliases),
            "protected_shared_rows": len(specification["protected_rows"])}


def rejects(callback):
    try:
        callback()
    except (ContractError, ValueError, TypeError, KeyError, OSError):
        return
    raise ContractError("Corrupt logging registration was admitted")


def controls(document, build, profile, evidence):
    contract = load_contract()
    delegated = contract["native"][0]
    protected = next(iter(contract["profiles"][profile]["protected_rows"]))
    current = next(iter(contract["profiles"][profile]["current_rows"]))
    corruptions = []
    for mode in ["missing_test", "wrong_program", "wrong_selector", "wrong_labels", "wrong_fixture", "stale_order",
                 "missing_setup", "extra_owner", "protected_command", "missing_protected", "current_relabel",
                 "missing_current_unit", "obsolete_bridge", "extra_consumer", "skip", "disabled", "duplicate"]:
        value = copy.deepcopy(document)
        rows = {row["name"]: row for row in value["tests"]}
        row = rows[delegated]
        def prop(name, item):
            row["properties"] = [old for old in row.get("properties", []) if old["name"] != name]
            row["properties"].append({"name": name, "value": item})
        if mode == "missing_test": value["tests"].remove(row)
        elif mode == "wrong_program": row["command"][2] = str(ROOT/"tests/parity/compare_log_manager.py")
        elif mode == "wrong_selector": row["command"][-1] = "invented"
        elif mode == "wrong_labels": prop("LABELS", [])
        elif mode == "wrong_fixture": prop("FIXTURES_REQUIRED", ["logging_cli"])
        elif mode == "stale_order": prop("DEPENDS", ["parity_logging_cli_source_contracts"])
        elif mode == "missing_setup": value["tests"].remove(rows[SETUP])
        elif mode == "extra_owner":
            row = rows[current]
            prop("FIXTURES_SETUP", [FIXTURE])
        elif mode == "protected_command": rows[protected]["command"][0] = "invented"
        elif mode == "missing_protected": value["tests"].remove(rows[protected])
        elif mode == "current_relabel":
            row = rows[current]
            prop("LABELS", ["historical_5_0_6"])
        elif mode == "missing_current_unit": value["tests"].remove(rows["migration_8_2_0_log_formatter_retained_contracts"])
        elif mode == "obsolete_bridge": value["tests"].append({"name": contract["obsolete_current_bridge_tests"][0]})
        elif mode == "extra_consumer":
            row = rows[current]
            prop("FIXTURES_REQUIRED", [FIXTURE])
        elif mode == "skip": prop("SKIP_RETURN_CODE", 1)
        elif mode == "disabled": prop("DISABLED", True)
        else: value["tests"].append(copy.deepcopy(row))
        corruptions.append(value)
    spec = importlib.util.spec_from_file_location("historical_logging_registration_imported", Path(__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    for module in [sys.modules[__name__], imported]:
        module.validate_registration(document, build, profile, evidence)
        for value in corruptions:
            rejects(lambda: module.validate_registration(value, build, profile, evidence))
        rejects(lambda: module.validate_registration(document, build, "invented", evidence))
        rejects(lambda: module.validate_registration(document, build, profile, evidence, {}))
    with tempfile.TemporaryDirectory(prefix="teaql_historical_logging_registration_") as directory:
        owned = Path(directory)
        marker = owned/"queried"
        fake = owned/"ctest"
        fake.write_text("#!/usr/bin/env python3\nfrom pathlib import Path\nPath("+repr(str(marker))+").write_text('called')\nraise SystemExit(1)\n")
        fake.chmod(0o700)
        env = dict(os.environ)
        env["PATH"] = str(owned)+os.pathsep+env.get("PATH", "")
        bad = owned/"bad.json"
        bad.write_text("{}")
        flags = ["-O"] if sys.flags.optimize else []
        command = [sys.executable, *flags, str(Path(__file__)), "--build-dir", str(build), "--profile", profile,
                   "--record-directory", str(evidence)]
        for arguments in [["--contracts", str(bad)], ["--profile", "invented"], ["--build-dir", str(owned/"missing")]]:
            step = subprocess.run(command+arguments, env=env, capture_output=True, text=True)
            require(step.returncode != 0 and not marker.exists(), "Invalid registration CLI input queried CTest")
        probe = owned/"fixture_probe"
        probe.mkdir()
        invalid = owned/"invalid_receipt"
        invalid.mkdir()
        (invalid/"report.json").write_text("{}")
        ran = owned/"consumer_ran"
        def quote(value):
            delimiter = "="
            while "]"+delimiter+"]" in str(value): delimiter += "="
            return "["+delimiter+"["+str(value)+"]"+delimiter+"]"
        setup = [sys.executable, *flags, str(PROGRAM), "--record-directory", str(invalid), "--check-test", delegated]
        consumer = [sys.executable, "-c", "__import__('pathlib').Path("+repr(str(ran))+").write_text('ran')"]
        (probe/"CTestTestfile.cmake").write_text(
            "add_test(rejected_receipt "+" ".join(map(quote, setup))+")\n"
            +"set_tests_properties(rejected_receipt PROPERTIES FIXTURES_SETUP "+FIXTURE+")\n"
            +"add_test(protected_consumer "+" ".join(map(quote, consumer))+")\n"
            +"set_tests_properties(protected_consumer PROPERTIES FIXTURES_REQUIRED "+FIXTURE+")\n")
        junit = probe/"results.xml"
        step = subprocess.run(["ctest", "--test-dir", str(probe), "--output-junit", str(junit)], capture_output=True, text=True)
        cases = {row.get("name"): row for row in ET.fromstring(junit.read_bytes()).iter("testcase")}
        require(step.returncode != 0 and set(cases) == {"rejected_receipt", "protected_consumer"}
                and cases["rejected_receipt"].find("failure") is not None
                and cases["protected_consumer"].find("skipped") is not None and not ran.exists(),
                "A rejected historical receipt did not block actual CTest consumers")
    require(not owned.exists(), "The owned registration/control directory remains")
    return {"registration_corruptions": len(corruptions), "direct_and_imported_helpers": True,
            "invalid_cli_before_ctest": 3, "fixture_failure_blocks_consumer": True, "owned_controls_removed": True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--profile", choices=["native", "modules_native"], required=True)
    parser.add_argument("--record-directory", type=Path, required=True)
    parser.add_argument("--contracts", type=Path, default=CONTRACT)
    parser.add_argument("--controls", action="store_true")
    args = parser.parse_args()
    contract = load_contract(args.contracts)
    require(args.build_dir.is_dir() and (args.build_dir/"CTestTestfile.cmake").is_file(),
            "An existing configured CTest build is required")
    document = strict_json(subprocess.check_output(["ctest", "--test-dir", str(args.build_dir), "--show-only=json-v1"], text=True))
    result = validate_registration(document, args.build_dir, args.profile, args.record_directory, contract)
    if args.controls: result.update(controls(document, args.build_dir, args.profile, args.record_directory))
    result["optimized"] = sys.flags.optimize
    print(json.dumps(result))


if __name__ == "__main__":
    try:
        main()
    except (ContractError, OSError, ValueError, subprocess.SubprocessError, ET.ParseError) as error:
        raise SystemExit("Historical logging registration rejected: "+str(error)) from error
