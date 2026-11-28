#!/usr/bin/env python3
"""Execute the two unchanged graph message unit tests from the locked Rust workspace."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile

from http_capability_contract import COMMIT, NOTICE, ROOT, ContractError, digest

NAMES = {"selected_view_positions_override_sparse_or_identity_sorted_preflight_order",
         "graph_preflight_resolves_child_errors_against_graph_origin_not_declaring_type"}


def validate_tests_log(raw):
    if type(raw) is not str or raw.count(NOTICE) > 1:
        raise ContractError("Malformed original graph message unit-test output")
    normalized = raw.replace(NOTICE, "")
    names = re.findall(r"^test entity_save::natural_message_tests::([a-z_]+) \.\.\. ok$", normalized, re.M)
    if (len(names) != 2 or set(names) != NAMES
            or len(re.findall(r"^test result: ok\. 2 passed; 0 failed; 0 ignored; 0 measured;", normalized, re.M)) != 1):
        raise ContractError("Expected exactly the two unchanged graph message tests")
    return sorted(names)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report-directory", type=Path, required=True)
    args = parser.parse_args()
    reference = ROOT / ".reference/teaql_rs_8_2_0"
    if (subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=reference, text=True).strip() != COMMIT
            or subprocess.check_output(["git", "status", "--porcelain"], cwd=reference, text=True).strip()):
        raise ContractError("The clean exact locked reference is required")
    if not os.environ.get("CC"):
        raise ContractError("Activate the locked toolchain")
    evidence = args.report_directory.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    if (evidence / "report.json").exists():
        raise ContractError("Inspect the existing original-unit run before replacing it")
    report = {"runtime_commit": COMMIT, "source_sha256": digest(reference / "teaql-runtime/src/entity_save/natural_message_tests.rs"),
              "commands": [], "whole_stage_complete": False, "free_bytes_before": shutil.disk_usage(ROOT).free}
    code = 1
    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_checker_graph_original_") as temporary:
            owned = Path(temporary)
            report["owned_directory"] = str(owned)
            try:
                archive = owned / "source.tar"
                with archive.open("wb") as output:
                    subprocess.run(["git", "archive", COMMIT], cwd=reference, stdout=output, check=True)
                with tarfile.open(archive) as source:
                    source.extractall(owned, filter="data")
                archive.unlink()
                sources = {str(p.relative_to(owned)): digest(p) for p in owned.rglob("*.rs")}
                lock = digest(owned / "Cargo.lock")
                overrides = {"CARGO_TARGET_DIR": str(owned / "target"), "CARGO_INCREMENTAL": "0",
                    "CARGO_PROFILE_DEV_DEBUG": "0", "CARGO_PROFILE_TEST_DEBUG": "0",
                    "CARGO_PROFILE_TEST_DEBUG_ASSERTIONS": "true",
                    "CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER": os.environ["CC"],
                    "TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"}
                environment = dict(os.environ)
                environment.update(overrides)
                report["environment_overrides"] = overrides
                argv = ["cargo", "test", "-p", "teaql-runtime", "--lib", "entity_save::natural_message_tests::",
                        "--locked", "--offline", "-j", "4", "--", "--test-threads=1"]
                log = evidence / "original_tests.log"
                with log.open("w") as output:
                    result = subprocess.run(argv, cwd=owned, env=environment, stdout=output, stderr=subprocess.STDOUT)
                report["commands"].append({"argv": argv, "exit_code": result.returncode, "log_sha256": digest(log)})
                if result.returncode:
                    raise ContractError("Original graph message tests failed; inspect " + str(log))
                names = validate_tests_log(log.read_text())
                after = {str(p.relative_to(owned)): digest(p) for p in owned.rglob("*.rs")
                         if "target" not in p.relative_to(owned).parts}
                if sources != after or digest(owned / "Cargo.lock") != lock:
                    raise ContractError("An original Rust source or dependency lock changed")
                report.update(tests_passed=2, test_names=sorted(names), unmodified_rust_sources=len(sources),
                    dependency_lock_sha256=lock,
                    rust_source_manifest_sha256=hashlib.sha256(json.dumps(sources, sort_keys=True).encode()).hexdigest())
                code = 0
            finally:
                report["owned_bytes_before_cleanup"] = sum(p.stat().st_size for p in owned.rglob("*")
                                                          if p.is_file() and not p.is_symlink())
    finally:
        report.update(exit_code=code, owned_directory_removed=owned is not None and not owned.exists(),
                      free_bytes_after_cleanup=shutil.disk_usage(ROOT).free)
        (evidence / "report.json").write_text(json.dumps(report, indent=2)+"\n")
    print("Unchanged original graph message tests:", report["tests_passed"])


if __name__ == "__main__":
    main()
