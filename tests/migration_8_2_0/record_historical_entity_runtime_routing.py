#!/usr/bin/env python3
"""Record actual selected current and historical CTest execution independently."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import xml.etree.ElementTree as ET

import historical_entity_runtime as h
import historical_entity_runtime_contract as consumer
from historical_logging_contract import validate_executed_commands

B = h.ROOT / "measurements/migration/2026_11_23_rust_8_2_0"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--profile", choices=["native", "modules_native"], required=True)
    args = parser.parse_args()
    profile = args.profile
    build = h.ROOT / ("build_modules_native" if profile == "modules_native" else "build_native_current")
    output = B / ("historical_entity_runtime_" + profile + "_run.json")
    h.require(not output.exists(), "Completed executions are immutable")
    evidence = B / "historical_entity_runtime_original"
    lock = h.validate_lock(h.strict_json(h.LOCK.read_text()))
    consumer.validate_evidence(h.strict_json((evidence / "report.json").read_text()), lock, evidence)
    raw = subprocess.check_output(["ctest", "--test-dir", str(build), "--show-only=json-v1"])
    document = h.strict_json(raw.decode())
    from historical_entity_runtime_registration import validate_registration
    registration = validate_registration(document, build, profile, evidence)
    tests = {row["name"]: row for row in document["tests"]}
    selected = list(lock["profiles"][0]["tests"])
    selected += ["migration_8_2_0_historical_entity_runtime_" + mode + "_" + kind
                 for mode in ["ordinary", "optimized"] for kind in ["registration", "controls"]]
    selected += ["migration_8_2_0_historical_logging_" + mode + "_registration" for mode in ["ordinary", "optimized"]]
    binaries = []
    if profile == "modules_native":
        selected += list(lock["profiles"][1]["tests"])
        selected += ["module_json_graph_views_context_contracts", "module_loaded_view_move_context_contracts"]
        binaries = [build / "modules" / ("teaql_module_" + stem + "_probe")
                    for stem in ["json_graph_views", "loaded_view_move"]]
    else:
        selected += ["parity_entity_runtime_driver_contracts", "parity_private_runtime_driver_contracts",
                     "json_graph_views_context_contracts", "loaded_view_move_context_contracts",
                     "entity_runtime_contracts", "entity_runtime_model_contracts"]
        selected += [name for name in tests if name.startswith(("migration_8_2_0_runtime_state_debug_",
                    "migration_8_2_0_runtime_subtype_", "migration_8_2_0_inherited_graph_ordinary_",
                    "migration_8_2_0_inherited_graph_optimized_", "migration_8_2_0_loaded_snapshot_cache_"))]
        binaries = [build / ("teaql_" + name) for name in ["json_graph_views_probe", "loaded_view_move_probe",
                    "entity_runtime_tests", "entity_runtime_model_tests", "runtime_state_debug_8_2_0_probe",
                    "runtime_subtype_8_2_0_probe", "inherited_graph_differential_8_2_0_probe",
                    "runtime_subtype_8_2_0_tests", "loaded_snapshot_cache_8_2_0_tests"]]
    h.require(len(selected) == len(set(selected)) and set(selected) <= set(tests), "Keep the complete explicit current selection")
    expected = h.helper.fixture_closure(document, selected)
    h.require(all(tests[name].get("command") for name in expected), "Every selected executable must finish linking first")
    sources = h.strict_json((B / "runtime_state_debug_source_freeze.json").read_text())["production_sha256"]
    h.require(all(h.digest(h.ROOT / name) == sha for name, sha in sources.items()), "Routing must not change current production")
    identity = {str(path.relative_to(h.ROOT)): {"sha256": h.digest(path), "bytes": path.stat().st_size} for path in binaries}
    prefix = "historical_entity_runtime_" + profile
    manifest = B / (prefix + "_inventory.json.gz")
    manifest.write_bytes(gzip.compress(raw, mtime=0))
    junit = B / (prefix + "_results.xml")
    command = ["ctest", "--test-dir", str(build), "-R", "^(" + "|".join(re.escape(name) for name in selected) + ")$",
               "--parallel", "4", "--output-on-failure", "--output-junit", str(junit)]
    log = B / (prefix + "_tests.log")
    with log.open("w") as stream:
        step = subprocess.run(command, cwd=h.ROOT, stdout=stream, stderr=subprocess.STDOUT)
    executed = B / (prefix + "_LastTest.log")
    shutil.copyfile(build / "Testing/Temporary/LastTest.log", executed)
    report = {"schema": "teaql.cpp.historical_entity_runtime_current_routing_run.v1", "profile": profile,
              "command": command, "exit_code": step.returncode, "selected": selected, "expected_closure": expected,
              "registration": registration, "binaries": identity, "production_source_sha256": sources,
              "artifacts": {str(path.relative_to(h.ROOT)): h.digest(path) for path in [manifest, junit, log, executed]},
              "runner_sha256": h.digest(Path(__file__)), "whole_stage_complete": False}
    output.write_text(json.dumps(report, indent=2) + "\n")
    h.require(step.returncode == 0, "Selected actual CTest execution failed: " + str(log))
    cases = list(ET.parse(junit).getroot().iter("testcase"))
    h.require(sorted(case.get("name") for case in cases) == expected and all(not any(
        case.find(name) is not None for name in ["failure", "error", "skipped"]) for case in cases),
        "Every selected current/historical check must execute without skips")
    validate_executed_commands(executed.read_text(), [tests[name]["command"] for name in expected])
    h.require(all(h.digest(h.ROOT / name) == sha for name, sha in sources.items()), "Current production changed during testing")
    print(json.dumps({"profile": profile, "passed": len(cases), "whole_stage_complete": False}))


if __name__ == "__main__":
    main()
