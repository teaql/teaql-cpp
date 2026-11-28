#!/usr/bin/env python3
"""Qualify locked operation-scope and propagation callback contracts."""
import argparse
import copy
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
REFERENCE = ROOT / ".reference/teaql_rs_8_2_0"
SOURCE = "teaql-runtime/src/telemetry.rs"
FIXTURE = HERE / "original_telemetry_activation.rs"
SCHEMA = "teaql.telemetry_activation.8.2.0.v1"
CASES = [
    {"name": f"{kind}/{mode}/{int(fail)}/{completion}", "kind": kind, "mode": mode,
     "business_failure": fail, "completion": completion}
    for kind in ["scope", "propagation"]
    for mode in ["once", "skip", "before", "after", "duplicate", "duplicate_after", "swallow"]
    for fail in [False, True]
    for completion in ["success", "failure", "failure_attributes"]
]


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def case_digest():
    return hashlib.sha256(json.dumps(CASES, sort_keys=True).encode()).hexdigest()


def equal(left, right):
    if type(left) is not type(right):
        return False
    if isinstance(left, dict):
        return left.keys() == right.keys() and all(equal(left[k], right[k]) for k in left)
    if isinstance(left, list):
        return len(left) == len(right) and all(equal(x, y) for x, y in zip(left, right))
    return left == right


def validate_observation(value, case):
    fields = {"values", "errors", "business_active", "activations", "drops", "successes",
              "failures", "completion_attributes", "correlation", "active_after"}
    if type(value) is not dict or value.keys() != fields:
        raise ValueError("Invalid activation observation fields")
    steps = 3 if case["kind"] == "scope" else 2
    for key in ["values", "errors"]:
        if type(value[key]) is not list or len(value[key]) != steps:
            raise ValueError("Invalid activation result count")
    if any(v is not None and (type(v) is not int or not 40 <= v <= 52) for v in value["values"]):
        raise ValueError("Invalid activation result type")
    for key in ["errors", "business_active"]:
        if type(value[key]) is not list or any(type(v) is not bool for v in value[key]):
            raise ValueError("Invalid activation boolean sequence")
    if not 2 <= len(value["business_active"]) <= 12:
        raise ValueError("Invalid activation business call count")
    for key in ["activations", "drops", "successes", "failures", "completion_attributes"]:
        if type(value[key]) is not int or not 0 <= value[key] <= 12:
            raise ValueError("Invalid activation counter")
    if any(type(value[k]) is not bool for k in ["correlation", "active_after"]):
        raise ValueError("Invalid activation state")


def validate_expected(expected):
    keys = {"schema", "runtime_commit", "source_sha256", "fixture_sha256", "cases_sha256", "observations"}
    original = subprocess.check_output(["git", "-C", str(REFERENCE), "show", f"{COMMIT}:{SOURCE}"])
    if type(expected) is not dict or expected.keys() != keys:
        raise ValueError("Invalid activation receipt fields")
    for key, value in {"schema": SCHEMA, "runtime_commit": COMMIT,
                       "source_sha256": hashlib.sha256(original).hexdigest(),
                       "fixture_sha256": digest(FIXTURE), "cases_sha256": case_digest()}.items():
        if expected[key] != value:
            raise ValueError("Activation receipt binding mismatch: " + key)
    observations = expected["observations"]
    if type(observations) is not dict or set(observations) != {c["name"] for c in CASES}:
        raise ValueError("Activation receipt does not cover the complete corpus")
    for case in CASES:
        validate_observation(observations[case["name"]], case)
    return expected


def observe(binary, case, environment=None):
    env = dict(os.environ if environment is None else environment)
    env.update({"TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"})
    with tempfile.TemporaryDirectory(prefix="teaql_activation_case_") as directory:
        completed = subprocess.run([str(Path(binary).resolve())], input=json.dumps(case),
                                   text=True, capture_output=True, cwd=directory, env=env, timeout=15)
    if completed.returncode or "AddressSanitizer" in completed.stderr or "runtime error:" in completed.stderr:
        raise RuntimeError(f"Activation observer failed: {case['name']}: {completed.stderr[-1200:]}")
    value = json.loads(completed.stdout)
    validate_observation(value, case)
    return value


def write(path, value):
    Path(path).write_text(json.dumps(value, indent=2) + "\n")


def collect_original(directory):
    directory = directory.resolve()
    directory.mkdir(parents=True, exist_ok=True)
    if subprocess.check_output(["git", "-C", str(REFERENCE), "rev-parse", "HEAD"], text=True).strip() != COMMIT:
        raise ValueError("The original must be the locked revision")
    if subprocess.check_output(["git", "-C", str(REFERENCE), "status", "--porcelain"], text=True).strip():
        raise ValueError("The original reference must be clean")
    if not os.environ.get("CC"):
        raise ValueError("Activate the locked toolchain first")
    report = {"runtime_commit": COMMIT, "case_count": len(CASES), "commands": [],
              "whole_stage_complete": False, "free_bytes_before": shutil.disk_usage(ROOT).free}
    started = time.monotonic()
    owned = None
    exit_code = 1
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_activation_original_") as temporary:
            owned = Path(temporary)
            report["owned_directory"] = str(owned)
            try:
                archive = owned / "source.tar"
                with archive.open("wb") as output:
                    subprocess.run(["git", "-C", str(REFERENCE), "archive", COMMIT], stdout=output, check=True)
                with tarfile.open(archive) as incoming:
                    incoming.extractall(owned, filter="data")
                archive.unlink()
                sources = {str(p.relative_to(owned)): digest(p) for p in owned.rglob("*.rs")}
                fixture = owned / "teaql-runtime/examples/cpp_migration_telemetry_activation.rs"
                if fixture.exists():
                    raise ValueError("The observer must not replace an existing source")
                fixture.parent.mkdir(exist_ok=True)
                fixture.write_bytes(FIXTURE.read_bytes())
                manifest = owned / "teaql-runtime/Cargo.toml"
                with manifest.open("a") as output:
                    output.write('\n[[example]]\nname = "cpp_migration_telemetry_activation"\npath = "examples/cpp_migration_telemetry_activation.rs"\n')
                env = dict(os.environ)
                overrides = {"CARGO_TARGET_DIR": str(owned / "target"), "CARGO_INCREMENTAL": "0",
                             "CARGO_PROFILE_DEV_DEBUG": "0", "CARGO_PROFILE_TEST_DEBUG": "0",
                             "CARGO_PROFILE_TEST_DEBUG_ASSERTIONS": "true",
                             "CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER": env["CC"],
                             "TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"}
                env.update(overrides)
                report["environment_overrides"] = overrides
                commands = [["cargo", "build", "-p", "teaql-runtime", "--example", "cpp_migration_telemetry_activation", "--locked", "--offline", "-j", "4"],
                            ["cargo", "test", "-p", "teaql-runtime", "--lib", "telemetry::tests::", "--locked", "--offline", "-j", "4", "--", "--test-threads=1"]]
                for index, command in enumerate(commands):
                    logfile = directory / f"original_{index}.log"
                    with logfile.open("w") as output:
                        result = subprocess.run(command, cwd=owned, env=env, stdout=output, stderr=subprocess.STDOUT)
                    report["commands"].append({"argv": command, "exit_code": result.returncode, "log": logfile.name})
                    if result.returncode:
                        raise RuntimeError("Original activation command failed: " + str(logfile))
                names = re.findall(r"^test telemetry::tests::([^ ]+) \.\.\. ok$", (directory / "original_1.log").read_text(), re.M)
                if set(names) != {"classifies_native_error_types_without_messages", "strips_forbidden_attributes_and_is_fail_open", "context_activation_is_fail_open", "duplicate_or_post_callback_adapter_fault_cannot_repeat_business_work"}:
                    raise ValueError("Original telemetry unit selection is incomplete")
                report["original_unit_tests"] = names
                observations = {case["name"]: observe(owned / "target/debug/examples/cpp_migration_telemetry_activation", case, env) for case in CASES}
                expected = {"schema": SCHEMA, "runtime_commit": COMMIT, "source_sha256": digest(owned / SOURCE),
                            "fixture_sha256": digest(FIXTURE), "cases_sha256": case_digest(), "observations": observations}
                validate_expected(expected)
                write(directory / "original_observations.json", expected)
                report["observations_sha256"] = digest(directory / "original_observations.json")
                report["observed_cases"] = len(observations)
                if any(digest(owned / path) != value for path, value in sources.items()):
                    raise ValueError("Original Rust source changed")
                report["production_source_unchanged"] = True
                exit_code = 0
            finally:
                report["disposable_file_bytes"] = sum(p.stat().st_size for p in owned.rglob("*") if p.is_file())
    finally:
        report.update({"exit_code": exit_code, "seconds": round(time.monotonic() - started, 2),
                       "disposable_outputs_removed": owned is None or not owned.exists()})
        write(directory / "report.json", report)
    print(f"Original telemetry activation: {len(CASES)} cases; four unit tests; owned outputs removed")


def controls(expected):
    specification = importlib.util.spec_from_file_location("imported_telemetry_activation", __file__)
    imported = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(imported)
    imported.validate_expected(expected)
    mutations = []
    for key in expected:
        value = copy.deepcopy(expected); del value[key]; mutations.append(value)
    for key in ["schema", "runtime_commit", "source_sha256", "fixture_sha256", "cases_sha256"]:
        value = copy.deepcopy(expected); value[key] = "corrupt"; mutations.append(value)
    for key, invalid in [("values", [True, 42, 43]), ("errors", [0, False, False]),
                         ("activations", True), ("business_active", [1, 0]), ("drops", -1),
                         ("correlation", 1), ("active_after", None)]:
        value = copy.deepcopy(expected); value["observations"][CASES[0]["name"]][key] = invalid; mutations.append(value)
    value = copy.deepcopy(expected); value["observations"]["unrequested"] = {}; mutations.append(value)
    for validator in [validate_expected, imported.validate_expected]:
        for value in mutations:
            try:
                validator(value)
            except ValueError:
                continue
            raise RuntimeError("Corrupt activation receipt was accepted")
    if equal(True, 1) or equal([True], [1]):
        raise RuntimeError("Activation comparison confused booleans and integers")
    with tempfile.TemporaryDirectory(prefix="teaql_activation_control_") as temporary:
        owned = Path(temporary); bad = owned / "bad.json"; marker = owned / "executed"; candidate = owned / "candidate"
        write(bad, mutations[0])
        candidate.write_text("#!/usr/bin/env python3\nfrom pathlib import Path\nPath(" + repr(str(marker)) + ").write_text('executed')\n")
        candidate.chmod(0o700)
        command = [sys.executable] + (["-O"] if sys.flags.optimize else []) + [str(Path(__file__).resolve()), "--expected", str(bad), "--cpp", str(candidate)]
        result = subprocess.run(command, capture_output=True, text=True, timeout=15)
        if result.returncode == 0 or marker.exists():
            raise RuntimeError("Invalid activation receipt reached candidate execution")
    print(f"Activation receipt controls: {len(mutations)} corrupt receipts, direct and imported; CLI rejected before candidate execution")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--collect-original", type=Path)
    parser.add_argument("--expected", type=Path)
    parser.add_argument("--cpp", type=Path)
    parser.add_argument("--controls", action="store_true")
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    if args.collect_original:
        if args.expected or args.cpp or args.controls or args.report:
            parser.error("Original collection is an independent mode")
        collect_original(args.collect_original)
        return
    if not args.expected or bool(args.cpp) == args.controls:
        parser.error("Select --expected and exactly one of --cpp or --controls")
    expected = validate_expected(json.loads(args.expected.read_text()))
    if args.controls:
        controls(expected)
        return
    mismatches = []
    for case in CASES:
        actual = observe(args.cpp, case)
        original = expected["observations"][case["name"]]
        if not equal(actual, original):
            mismatches.append({"name": case["name"], "original": original, "candidate": actual})
    report = {"runtime_commit": COMMIT, "case_count": len(CASES), "matched": len(CASES) - len(mismatches),
              "expected_sha256": digest(args.expected), "candidate_sha256": digest(args.cpp),
              "mismatches": mismatches, "whole_stage_complete": False}
    if args.report:
        write(args.report, report)
    print(f"Telemetry activation observations: {report['matched']}/{len(CASES)}")
    if mismatches:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
