#!/usr/bin/env python3
"""Qualify public helper observations and the bounded membership Policy correction."""
import argparse
from copy import deepcopy
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time
import xml.etree.ElementTree as ET
from run_runtime_helper_profile import PROFILES as PREVIOUS_PROFILES

ROOT=Path(__file__).resolve().parents[2]
BASE=ROOT/'measurements/migration/2026_11_23_rust_8_2_0'
PROFILES={name:deepcopy(PREVIOUS_PROFILES[name]) for name in ['native','sanitize']}
for profile in PROFILES.values():
    profile['targets'].extend(['teaql_runtime_helper_8_2_0_probe','teaql_statistical_membership_8_2_0_audit'])
    profile['count']+=8
    profile['selection']=profile['selection'][:-2]+'|migration_8_2_0_statistical_membership_.*)$'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def validate_tests(path, profile):
    cases = list(ET.parse(path).getroot().iter("testcase"))
    names = [case.get("name") for case in cases]
    if (len(cases) != profile["count"] or len(set(names)) != len(names)
            or any(not isinstance(name, str) or not re.fullmatch(profile["selection"], name) for name in names)
            or any(case.find("failure") is not None or case.find("error") is not None
                   or case.find("skipped") is not None or case.get("status") not in (None, "run") for case in cases)):
        raise RuntimeError("The profile must execute its complete, unique, non-skipped selection")
    return cases


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile", choices=PROFILES)
    arguments = parser.parse_args()
    profile = PROFILES[arguments.profile]
    freeze_path = BASE / "helper_membership_source_freeze.json"
    freeze = json.loads(freeze_path.read_text())
    report = {"scope": "Public runtime-helper differential and all supported statistical membership admission locations with one explicit source compatibility exception; complete M0-M7 remains open",
              "profile": arguments.profile, "source_freeze_sha256": digest(freeze_path),
              "commands": [], "tests_passed": 0}
    environment = os.environ.copy()
    if arguments.profile == "sanitize":
        environment.update(ASAN_OPTIONS="detect_leaks=0", UBSAN_OPTIONS="halt_on_error=1")
        report["environment_overrides"] = {name: environment[name] for name in ("ASAN_OPTIONS", "UBSAN_OPTIONS")}
    for name, checksum in freeze["source_hashes"].items():
        if digest(ROOT / name) != checksum:
            raise RuntimeError("The source freeze does not match the profile input")
    junit = BASE / f"helper_membership_{arguments.profile}.xml"
    commands = [["cmake", "--preset", arguments.profile],
                ["cmake", "--build", "--preset", arguments.profile, "--parallel", str(profile["jobs"]), "--target", *profile["targets"]],
                ["ctest", "--test-dir", profile["directory"], "-R", profile["selection"], "--parallel", "4", "--output-on-failure", "--output-junit", str(junit)]]
    started = time.monotonic()
    code = 1
    try:
        with (BASE / f"helper_membership_{arguments.profile}.log").open("w") as log:
            for command in commands:
                step = subprocess.run(command, cwd=ROOT, env=environment, stdout=log, stderr=subprocess.STDOUT)
                report["commands"].append({"argv": command, "exit_code": step.returncode})
                if step.returncode:
                    raise RuntimeError(f"Profile {arguments.profile} failed; inspect its retained log")
        cases = validate_tests(junit, profile)
        report["tests_passed"] = len(cases)
        report["test_names"] = [case.get("name") for case in cases]
        report["binaries"] = {target: digest(ROOT / profile["directory"] / ("modules/" if arguments.profile == "modules_native" else "") / target) for target in profile["targets"]}
        code = 0
    finally:
        unchanged = all(digest(ROOT / name) == checksum for name, checksum in freeze["source_hashes"].items())
        report.update(source_hashes_unchanged=unchanged, exit_code=code, seconds=round(time.monotonic() - started, 2))
        (BASE / f"helper_membership_{arguments.profile}.json").write_text(json.dumps(report, indent=2) + "\n")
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
