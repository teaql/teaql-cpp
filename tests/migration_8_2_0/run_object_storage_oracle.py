#!/usr/bin/env python3
"""Collect public object-storage observations from the locked, unchanged runtime sources."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile

from object_storage_contract import (COMMIT, CORPUS, FIXTURE, ROOT, SCHEMA,
    ContractError, digest, observe, reference_hashes, strict_json, validate_corpus, validate_expected, validate_tests_log)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report-directory", type=Path, required=True)
    args = parser.parse_args()
    cases = validate_corpus(strict_json(CORPUS.read_text()))
    reference = ROOT / ".reference/teaql_rs_8_2_0"
    if (subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=reference, text=True).strip() != COMMIT
            or subprocess.check_output(["git", "status", "--porcelain"], cwd=reference, text=True).strip()):
        raise ContractError("The clean exact locked reference is required")
    if not os.environ.get("CC"):
        raise ContractError("Activate the locked toolchain")
    evidence = args.report_directory.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    if (evidence / "report.json").exists():
        raise ContractError("Inspect the existing run before replacing it")
    report = {"runtime_commit": COMMIT, "commands": [], "case_count": len(cases),
              "fixture_sha256": digest(FIXTURE), "corpus_sha256": digest(CORPUS),
              "whole_stage_complete": False, "free_bytes_before": shutil.disk_usage(ROOT).free}
    owned = None
    code = 1
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_object_storage_original_") as temporary:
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
                example = owned / "teaql-runtime/examples/cpp_migration_object_storage.rs"
                if example.exists():
                    raise ContractError("The probe must not replace an original source")
                example.parent.mkdir(exist_ok=True)
                example.write_bytes(FIXTURE.read_bytes())
                manifest = owned / "teaql-runtime/Cargo.toml"
                report["original_manifest_sha256"] = digest(manifest)
                with manifest.open("a") as output:
                    output.write('\n[[example]]\nname = "cpp_migration_object_storage"\npath = "examples/cpp_migration_object_storage.rs"\n')
                report["augmented_manifest_sha256"] = digest(manifest)
                env = dict(os.environ)
                overrides = {"CARGO_TARGET_DIR": str(owned / "target"), "CARGO_INCREMENTAL": "0",
                             "CARGO_PROFILE_DEV_DEBUG": "0", "CARGO_PROFILE_TEST_DEBUG": "0",
                             "CARGO_PROFILE_DEV_DEBUG_ASSERTIONS": "true",
                             "CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER": env["CC"],
                             "TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"}
                env.update(overrides)
                report["environment_overrides"] = overrides
                argv = ["cargo", "build", "-p", "teaql-runtime", "--example",
                        "cpp_migration_object_storage", "--locked", "--offline", "-j", "4"]
                log = evidence / "original_build.log"
                with log.open("w") as output:
                    result = subprocess.run(argv, cwd=owned, env=env, stdout=output, stderr=subprocess.STDOUT)
                report["commands"].append({"argv": argv, "exit_code": result.returncode,
                                           "log_sha256": digest(log)})
                if result.returncode:
                    raise ContractError("Original public object-storage probe compilation failed; inspect " + str(log))
                executable = owned / "target/debug/examples/cpp_migration_object_storage"
                report["original_binary_sha256"] = digest(executable)
                observations = {}
                outputs = {}
                for case in cases:
                    report["last_case_started"] = case["name"]
                    value, output = observe(executable, case, env)
                    observations[case["name"]] = value
                    outputs[case["name"]] = output
                unit_argv = ["cargo", "test", "-p", "teaql-core", "-p", "teaql-runtime", "--lib",
                             "object_storage::tests::", "--locked", "--offline", "-j", "4", "--", "--test-threads=1"]
                unit_log = evidence / "original_tests.log"
                with unit_log.open("w") as output:
                    unit_result = subprocess.run(unit_argv, cwd=owned, env=env, stdout=output, stderr=subprocess.STDOUT)
                report["commands"].append({"argv": unit_argv, "exit_code": unit_result.returncode,
                                           "log_sha256": digest(unit_log)})
                if unit_result.returncode:
                    raise ContractError("Unchanged original storage tests failed")
                report["original_test_names"] = validate_tests_log(unit_log.read_text())
                report["original_tests_passed"] = len(report["original_test_names"])
                after = {str(p.relative_to(owned)): digest(p) for p in owned.rglob("*.rs")
                         if "target" not in p.relative_to(owned).parts and p != example}
                if sources != after or digest(owned / "Cargo.lock") != lock:
                    raise ContractError("An original source or dependency lock changed")
                expected = {"schema": SCHEMA, "runtime_commit": COMMIT, "corpus_sha256": digest(CORPUS),
                            "fixture_sha256": digest(FIXTURE), "source_sha256": reference_hashes(),
                            "observations": observations}
                validate_expected(expected, cases)
                (evidence / "original_observations.json").write_text(json.dumps(expected, indent=2) + "\n")
                (evidence / "protocol_outputs.json").write_text(json.dumps(outputs, indent=2) + "\n")
                report.update(observed_cases=len(observations), unmodified_rust_sources=len(sources),
                              dependency_lock_sha256=lock,
                              rust_source_manifest_sha256=hashlib.sha256(json.dumps(sources, sort_keys=True).encode()).hexdigest(),
                              observations_sha256=digest(evidence / "original_observations.json"))
                code = 0
            finally:
                report["owned_bytes_before_cleanup"] = sum(p.stat().st_size for p in owned.rglob("*")
                                                          if p.is_file() and not p.is_symlink())
    finally:
        report.update(exit_code=code, owned_directory_removed=owned is not None and not owned.exists(),
                      free_bytes_after_cleanup=shutil.disk_usage(ROOT).free)
        (evidence / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    print("Original public object-storage observations:", report["observed_cases"])


if __name__ == "__main__":
    main()
