#!/usr/bin/env python3
"""Execute locked generated-list ownership and local-result tests without source changes."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile

from run_runtime_operation_observation_original import COMMIT, ROOT, digest, validate_test_log


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report-directory", type=Path, required=True)
    args = parser.parse_args()
    reference = ROOT / ".reference/teaql_rs_8_2_0"
    revision = subprocess.check_output(["git", "-C", str(reference), "rev-parse", "HEAD"], text=True).strip()
    if revision != COMMIT or subprocess.check_output(
            ["git", "-C", str(reference), "status", "--porcelain"], text=True).strip():
        raise ValueError("Original list tests require the clean locked Rust reference")
    if not os.environ.get("CC"):
        raise ValueError("Activate the locked toolchain first")
    evidence = args.report_directory.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    if (evidence / "report.json").exists():
        raise ValueError("Inspect the previous original report before replacing it")
    report = {"runtime_commit": COMMIT, "commands": [], "tests": [],
              "whole_stage_complete": False, "free_bytes_before": shutil.disk_usage(ROOT).free,
              "validator_sha256": digest(Path(__file__).with_name("run_runtime_operation_observation_original.py"))}
    owned = None
    code = 1
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_generated_list_original_") as temporary:
            owned = Path(temporary)
            report["owned_directory"] = str(owned)
            try:
                archive = owned / "source.tar"
                with archive.open("wb") as output:
                    subprocess.run(["git", "-C", str(reference), "archive", COMMIT], stdout=output, check=True)
                with tarfile.open(archive) as incoming:
                    incoming.extractall(owned, filter="data")
                archive.unlink()
                sources = {str(path.relative_to(owned)): digest(path) for path in owned.rglob("*.rs")}
                environment = dict(os.environ)
                overrides = {"CARGO_TARGET_DIR": str(owned / "target"), "CARGO_INCREMENTAL": "0",
                             "CARGO_PROFILE_DEV_DEBUG": "0", "CARGO_PROFILE_TEST_DEBUG": "0",
                             "CARGO_PROFILE_TEST_DEBUG_ASSERTIONS": "true",
                             "CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER": environment["CC"],
                             "TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"}
                environment.update(overrides)
                report["environment_overrides"] = overrides
                for index, (package, selection, expected) in enumerate([
                        ("teaql-runtime", "requested_list_count_tests::generated_list_owns_children_without_leaking_to_other_context_or_later_query", 1),
                        ("teaql-runtime", "requested_list_count_tests::concurrent_lists_get_independent_roots_and_failure_keeps_original_error", 1),
                        ("teaql-runtime", "runtime_logging::tests::no_sdk_generic_execution_logs_without_sql_metadata_or_metadata_thunks", 1),
                        ("teaql-runtime", "runtime_logging::tests::no_sdk_generated_owner_and_failed_local_output_keep_execution_results", 1)]):
                    argv = ["cargo", "test", "-p", package, "--lib", selection,
                            "--locked", "--offline", "-j", "4", "--", "--test-threads=1"]
                    logfile = evidence / f"original_{index}.log"
                    with logfile.open("w") as output:
                        result = subprocess.run(argv, cwd=owned, env=environment,
                                                stdout=output, stderr=subprocess.STDOUT)
                    report["commands"].append({"argv": argv, "exit_code": result.returncode,
                                               "log": logfile.name, "log_sha256": digest(logfile)})
                    names = validate_test_log(logfile.read_text(), result.returncode, selection, expected)
                    report["tests"].extend(names)
                after = {str(path.relative_to(owned)): digest(path) for path in owned.rglob("*.rs")
                         if "target" not in path.relative_to(owned).parts}
                if sources != after:
                    raise ValueError("Original Rust source changed during the test run")
                report["unmodified_rust_sources"] = len(sources)
                report["rust_source_manifest_sha256"] = hashlib.sha256(
                    json.dumps(sources, sort_keys=True).encode()).hexdigest()
                report["tests_passed"] = len(report["tests"])
                code = 0
            finally:
                report["owned_bytes_before_cleanup"] = sum(
                    path.stat().st_size for path in owned.rglob("*") if path.is_file() and not path.is_symlink())
    finally:
        report["owned_directory_removed"] = owned is not None and not owned.exists()
        report["exit_code"] = code
        report["free_bytes_after_cleanup"] = shutil.disk_usage(ROOT).free
        (evidence / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    print("Unmodified original generated-list tests: " + str(report["tests_passed"]))


if __name__ == "__main__":
    main()
