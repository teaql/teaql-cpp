#!/usr/bin/env python3
"""Run locked public inheritance observations and original tests in an owned tree."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile

import joined_inheritance_contract as c


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report-directory", type=Path, required=True)
    args = parser.parse_args()
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    reference = c.ROOT / ".reference/teaql_rs_8_2_0"

    def git(*arguments):
        return subprocess.check_output(["git", "-C", str(reference), *arguments], text=True).strip()

    c.require(git("rev-parse", "HEAD") == c.COMMIT and not git("status", "--porcelain"),
              "The exact clean Rust reference is required")
    c.require(os.environ.get("CC"), "Activate the locked tools before original execution")
    evidence = args.report_directory.resolve()
    c.require(not evidence.exists(), "Preserve previous original inheritance evidence")
    c.require(shutil.disk_usage(c.ROOT).free > 5 * 1024**3, "The owned original build needs free space")
    evidence.mkdir(parents=True)
    report = {"schema": "teaql.cpp.joined_inheritance_original.v1", "runtime_commit": c.COMMIT,
              "case_count": len(cases), "commands": [], "fixture_sha256": c.digest(c.FIXTURE),
              "corpus_sha256": c.digest(c.CORPUS), "source_sha256": c.reference_hashes(),
              "runner_sha256": c.digest(__file__), "contract_sha256": c.digest(c.__file__),
              "whole_stage_complete": False, "free_bytes_before": shutil.disk_usage(c.ROOT).free}
    report["rustc_version"] = subprocess.check_output(["rustc", "--version", "--verbose"], text=True)
    report["cargo_version"] = subprocess.check_output(["cargo", "--version"], text=True).strip()
    report["source_only_provider_test_count"] = 10
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_joined_original_") as directory:
            owned = Path(directory)
            report["owned_directory"] = str(owned)
            sources = {}
            try:
                archive = owned / "source.tar"
                with archive.open("wb") as output:
                    subprocess.run(["git", "archive", c.COMMIT], cwd=reference, stdout=output, check=True)
                with tarfile.open(archive) as source:
                    source.extractall(owned, filter="data")
                archive.unlink()
                sources = {str(p.relative_to(owned)): c.digest(p) for p in owned.rglob("*.rs")}
                c.require(sources, "Original Rust sources are missing")
                report["original_sources_sha256"] = sources
                report["original_lock_sha256"] = c.digest(owned / "Cargo.lock")
                fixture = owned / "teaql-provider-sqlite/examples/cpp_joined_inheritance.rs"
                c.require(not fixture.exists(), "The observer must not replace original source")
                fixture.parent.mkdir(exist_ok=True)
                fixture.write_bytes(c.FIXTURE.read_bytes())
                manifest = owned / "teaql-provider-sqlite/Cargo.toml"
                report["original_manifest_sha256"] = c.digest(manifest)
                with manifest.open("a") as output:
                    output.write('\n[[example]]\nname = "cpp_joined_inheritance"\npath = "examples/cpp_joined_inheritance.rs"\n')
                report["augmented_manifest_sha256"] = c.digest(manifest)
                env = dict(os.environ)
                overrides = {"CARGO_TARGET_DIR": str(owned / "target"), "CARGO_INCREMENTAL": "0",
                    "CARGO_PROFILE_DEV_DEBUG": "0", "CARGO_PROFILE_DEV_DEBUG_ASSERTIONS": "true",
                    "CARGO_PROFILE_TEST_DEBUG": "0", "CARGO_PROFILE_TEST_DEBUG_ASSERTIONS": "true",
                    "CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER": env["CC"],
                    "TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"}
                env.update(overrides)
                report["environment_overrides"] = overrides
                commands = [(["cargo", "build", "-p", "teaql-provider-sqlite", "--example", "cpp_joined_inheritance"], None),
                            (["cargo", "test", "-p", "teaql-core", "--test", "inheritance_metadata"], 3),
                            (["cargo", "test", "-p", "teaql-data-service", "--test", "inheritance_log_policy"], 2),
                            (["cargo", "test", "-p", "teaql-runtime", "--test", "inheritance_id_space"], 1),
                            (["cargo", "test", "-p", "teaql-sql", "--lib", "inheritance::tests"], 3),
                            (["cargo", "test", "-p", "teaql-provider-sqlite", "--lib", "inheritance_tests::"], 10)]
                total = 0
                for index, (command, count) in enumerate(commands):
                    command += ["--locked", "--offline", "-j", "4"]
                    log = evidence / f"original_{index}.log"
                    with log.open("w") as output:
                        result = subprocess.run(command, cwd=owned, env=env, stdout=output, stderr=subprocess.STDOUT)
                    report["commands"].append({"argv": command, "exit_code": result.returncode,
                                               "log_sha256": c.digest(log), "expected_test_count": count})
                    c.require(result.returncode == 0, "An original inheritance command failed")
                    if count is not None:
                        match = re.search(r"test result: ok\. (\d+) passed; 0 failed; 0 ignored", log.read_text())
                        c.require(match is not None and int(match.group(1)) == count, "The original test selection differs")
                        total += count
                report["original_tests_passed"] = total
                executable = owned / "target/debug/examples/cpp_joined_inheritance"
                observations = c.observe(executable, cases, env, original=True)
                record = {"schema": c.SCHEMA, "runtime_commit": c.COMMIT, "corpus_sha256": c.digest(c.CORPUS),
                          "fixture_sha256": c.digest(c.FIXTURE), "source_sha256": c.reference_hashes(),
                          "observations": observations}
                c.validate_expected(record, cases)
                (evidence / "observations.json").write_text(json.dumps(record, ensure_ascii=False, indent=2) + "\n")
                report["observations_sha256"] = c.digest(evidence / "observations.json")
                report["binary_sha256"] = c.digest(executable)
                report["exit_code"] = 0
            finally:
                report["original_source_count"] = len(sources)
                report["original_sources_unchanged"] = bool(sources) and all(c.digest(owned / name) == value for name, value in sources.items())
                report["lock_unchanged"] = c.digest(owned / "Cargo.lock") == report["original_lock_sha256"]
                report["disposable_file_bytes"] = sum(p.stat().st_size for p in owned.rglob("*") if p.is_file())
                report["reference_still_clean"] = not git("status", "--porcelain")
                report["reference_sources_unchanged"] = c.same(report["source_sha256"], c.reference_hashes())
                report["exit_code"] = report.get("exit_code", 1)
                (evidence / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    finally:
        report["disposable_outputs_removed"] = not Path(report["owned_directory"]).exists()
        report["free_bytes_after"] = shutil.disk_usage(c.ROOT).free
        (evidence / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    c.require(all(report.get(key) is True for key in ["original_sources_unchanged", "lock_unchanged",
              "disposable_outputs_removed", "reference_still_clean", "reference_sources_unchanged"]),
              "Original inheritance integrity or cleanup failed")
    print(json.dumps({"cases": len(cases), "original_tests": report["original_tests_passed"],
                      "source_only_provider_tests": 10, "removed_bytes": report["disposable_file_bytes"]}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("Original joined inheritance rejected: " + str(error)) from error
