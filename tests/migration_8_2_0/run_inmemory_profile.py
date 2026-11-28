#!/usr/bin/env python3
"""Run the bounded profile selection and record terminal build/test identities."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
BASE = ROOT / "measurements/migration/2026_11_23_rust_8_2_0"
PROFILES = {
    "native": {"directory": "build_native_current", "jobs": 4, "count": 18,
               "targets": ["teaql_inmemory_8_2_0_tests", "teaql_inmemory_8_2_0_probe", "teaql_inmemory_tests",
                           "teaql_sql_dialect_tests", "teaql_query_model_tests", "teaql_general_query_tests", "teaql_generated_core_query_view_tests"],
               "selection": "^(migration_8_2_0_inmemory_.*|inmemory_context_contracts|sql_dialect_contracts|query_model_contracts|general_query_context_contracts|generated_core_query_view_context_contracts)$"},
    "sanitize": {"directory": "build_sanitize_current", "jobs": 2, "count": 12,
                 "targets": ["teaql_inmemory_8_2_0_tests", "teaql_inmemory_8_2_0_probe", "teaql_inmemory_tests"],
                 "selection": "^(migration_8_2_0_inmemory_(integers|decimals|errors|pipeline|comparisons|distinct|failure_order|boundaries|ownership|sql|differential)|inmemory_context_contracts)$"},
    "modules_native": {"directory": "build_modules_native", "jobs": 4, "count": 2,
                       "targets": ["teaql_inmemory_8_2_0_module_lookup", "teaql_module_contracts"],
                       "selection": "^(migration_8_2_0_inmemory_module_lookup|module_import_contracts)$"},
}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile", choices=PROFILES)
    arguments = parser.parse_args()
    profile = PROFILES[arguments.profile]
    freeze_path = BASE / "inmemory_source_freeze.json"
    freeze = json.loads(freeze_path.read_text())
    report = {"scope": "Selected public row-engine, ownership and import contracts; not full M3 acceptance",
              "profile": arguments.profile, "source_freeze_sha256": digest(freeze_path),
              "commands": [], "tests_passed": 0}
    environment = os.environ.copy()
    if arguments.profile == "sanitize":
        environment.update(ASAN_OPTIONS="detect_leaks=0", UBSAN_OPTIONS="halt_on_error=1")
        report["environment_overrides"] = {name: environment[name] for name in ("ASAN_OPTIONS", "UBSAN_OPTIONS")}
    for name, checksum in freeze["source_hashes"].items():
        if digest(ROOT / name) != checksum:
            raise RuntimeError("The source freeze does not match the profile input")
    junit = BASE / f"inmemory_{arguments.profile}.xml"
    commands = [["cmake", "--preset", arguments.profile],
                ["cmake", "--build", "--preset", arguments.profile, "--parallel", str(profile["jobs"]), "--target", *profile["targets"]],
                ["ctest", "--test-dir", profile["directory"], "-R", profile["selection"], "--parallel", "4", "--output-on-failure", "--output-junit", str(junit)]]
    started = time.monotonic()
    code = 1
    try:
        with (BASE / f"inmemory_{arguments.profile}.log").open("w") as log:
            for command in commands:
                step = subprocess.run(command, cwd=ROOT, env=environment, stdout=log, stderr=subprocess.STDOUT)
                report["commands"].append({"argv": command, "exit_code": step.returncode})
                if step.returncode:
                    raise RuntimeError(f"Profile {arguments.profile} failed; inspect its retained log")
        cases = list(ET.parse(junit).getroot().iter("testcase"))
        if len(cases) != profile["count"] or any(case.find("failure") is not None or case.find("skipped") is not None or case.get("status") not in (None, "run") for case in cases):
            raise RuntimeError("The profile must execute its complete non-skipped selection")
        report["tests_passed"] = len(cases)
        report["test_names"] = [case.get("name") for case in cases]
        report["binaries"] = {target: digest(ROOT / profile["directory"] / ("modules/" if target == "teaql_module_contracts" else "") / target) for target in profile["targets"]}
        code = 0
    finally:
        unchanged = all(digest(ROOT / name) == checksum for name, checksum in freeze["source_hashes"].items())
        report.update(source_hashes_unchanged=unchanged, exit_code=code, seconds=round(time.monotonic() - started, 2))
        (BASE / f"inmemory_{arguments.profile}.json").write_text(json.dumps(report, indent=2) + "\n")
        print(json.dumps({key: report[key] for key in ("profile", "tests_passed", "exit_code", "source_hashes_unchanged", "seconds")}))
    if not unchanged:
        raise RuntimeError("A profile input changed during qualification")
    return code


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, RuntimeError, subprocess.SubprocessError, ET.ParseError) as failure:
        print(str(failure), file=sys.stderr)
        raise SystemExit(1)
