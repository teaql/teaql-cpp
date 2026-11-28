#!/usr/bin/env python3
"""Execute unmodified locked request-observation unit tests in an owned Rust build."""
import argparse
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def validate_test_log(text, exit_code, selection, expected_count):
    if type(text) is not str or type(exit_code) is not int or exit_code != 0:
        raise ValueError("The original test command must exit successfully")
    if type(expected_count) is not int or not 1 <= expected_count <= 1000:
        raise ValueError("The expected test count must be a positive integer")
    names = re.findall(r"^test ([^ ]+) \.\.\.", text, re.M)
    summaries = re.findall(r"^test result: ok\. (\d+) passed; (\d+) failed; (\d+) ignored;", text, re.M)
    if (len(names) != expected_count or len(set(names)) != expected_count
            or any(selection not in name for name in names)
            or summaries != [(str(expected_count), "0", "0")]
            or re.search(r"^(?:FAILED|test result: FAILED)| \.\.\. FAILED", text, re.M)):
        raise ValueError("The original test selection is incomplete or unrelated")
    return names


def controls(logfile):
    selection = "runtime_logging::tests::native_rule_categories_are_local_and_sdk_errors_remain_unchanged"
    text = logfile.read_text()
    specification = importlib.util.spec_from_file_location("imported_request_original", __file__)
    imported = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(imported)
    mutations = [(text, 1, selection, 1), (text, 0, "unrelated_test", 1),
                 (text, 0, selection, True),
                 (text.replace("test result: ok.", "test result: FAILED."), 0, selection, 1),
                 (text.replace("1 passed;", "2 passed;"), 0, selection, 1),
                 (text + "\ntest " + selection + " ... ok\n", 0, selection, 1),
                 (text.replace("test " + selection, "missing " + selection), 0, selection, 1)]
    for validator in [validate_test_log, imported.validate_test_log]:
        validator(text, 0, selection, 1)
        for args in mutations:
            try:
                validator(*args)
            except ValueError:
                continue
            raise RuntimeError("Corrupt original request evidence was accepted")
    print("Original request controls: seven corrupt logs/decisions rejected, direct and imported")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report-directory", type=Path)
    parser.add_argument("--control-log", type=Path)
    args = parser.parse_args()
    if bool(args.report_directory) == bool(args.control_log):
        parser.error("Select exactly one of --report-directory and --control-log")
    if args.control_log:
        controls(args.control_log)
        return
    reference = ROOT / ".reference/teaql_rs_8_2_0"
    if subprocess.check_output(["git", "-C", str(reference), "rev-parse", "HEAD"], text=True).strip() != COMMIT:
        raise ValueError("The Rust reference must be the locked commit")
    if subprocess.check_output(["git", "-C", str(reference), "status", "--porcelain"], text=True).strip():
        raise ValueError("The Rust reference must be clean")
    if not os.environ.get("CC"):
        raise ValueError("Activate the locked toolchain first")
    evidence = args.report_directory.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    if (evidence / "report.json").exists():
        raise ValueError("Inspect retained evidence before replacing an original run")
    report = {"runtime_commit": COMMIT, "commands": [], "whole_stage_complete": False,
              "free_bytes_before": shutil.disk_usage(ROOT).free}
    started = time.monotonic()
    owned = None
    code = 1
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_request_original_") as temporary:
            owned = Path(temporary)
            report["owned_directory"] = str(owned)
            try:
                archive = owned / "source.tar"
                with archive.open("wb") as output:
                    subprocess.run(["git", "-C", str(reference), "archive", COMMIT], stdout=output, check=True)
                with tarfile.open(archive) as incoming:
                    incoming.extractall(owned, filter="data")
                archive.unlink()
                sources = {str(p.relative_to(owned)): digest(p) for p in owned.rglob("*.rs")}
                environment = dict(os.environ)
                overrides = {"CARGO_TARGET_DIR": str(owned / "target"), "CARGO_INCREMENTAL": "0",
                             "CARGO_PROFILE_DEV_DEBUG": "0", "CARGO_PROFILE_TEST_DEBUG": "0",
                             "CARGO_PROFILE_TEST_DEBUG_ASSERTIONS": "true",
                             "CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER": environment["CC"],
                             "TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"}
                environment.update(overrides)
                report["environment_overrides"] = overrides
                selections = [
                    ("runtime_logging::tests::native_rule_categories_are_local_and_sdk_errors_remain_unchanged", 1),
                    ("runtime_logging::tests::no_sdk_generated_owner_and_failed_local_output_keep_execution_results", 1),
                    ("telemetry_mutation::tests::", 7),
                ]
                passed = []
                for index, (selection, expected_count) in enumerate(selections):
                    argv = ["cargo", "test", "-p", "teaql-runtime", "--lib", selection, "--locked", "--offline", "-j", "4", "--", "--test-threads=1"]
                    logfile = evidence / f"original_{index}.log"
                    with logfile.open("w") as output:
                        completed = subprocess.run(argv, cwd=owned, env=environment, stdout=output, stderr=subprocess.STDOUT)
                    report["commands"].append({"argv": argv, "exit_code": completed.returncode, "log": logfile.name})
                    if completed.returncode:
                        raise RuntimeError("Original request test failed: " + str(logfile))
                    names = validate_test_log(logfile.read_text(), completed.returncode, selection, expected_count)
                    passed.extend(names)
                if any(digest(owned / path) != value for path, value in sources.items()):
                    raise ValueError("Original production or test source changed")
                report["production_and_test_source_unchanged"] = True
                report["original_tests_passed"] = passed
                code = 0
            finally:
                report["disposable_file_bytes"] = sum(p.stat().st_size for p in owned.rglob("*") if p.is_file())
    finally:
        report.update({"exit_code": code, "seconds": round(time.monotonic() - started, 2),
                       "disposable_outputs_removed": owned is None or not owned.exists()})
        (evidence / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    print("Original request observation: nine tests passed; source unchanged; owned outputs removed")


if __name__ == "__main__":
    main()
