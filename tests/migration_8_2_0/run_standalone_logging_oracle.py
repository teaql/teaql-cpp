#!/usr/bin/env python3
"""Execute original standalone logging entry points without rewriting production."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile

from standalone_logging_contract import (COMMIT, CORPUS, FIXTURE, ROOT, SCHEMA,
    ContractError, digest, observe, reference_hashes, strict_json, validate_corpus,
    validate_expected, validate_tests_log)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report-directory", type=Path, required=True)
    parser.add_argument("--corpus", type=Path, default=CORPUS)
    args = parser.parse_args()
    cases = validate_corpus(strict_json(args.corpus.read_text()))
    if args.corpus.resolve() != CORPUS.resolve():
        raise ContractError("Select the canonical standalone corpus path")
    reference = ROOT / ".reference/teaql_rs_8_2_0"
    if (subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=reference, text=True).strip() != COMMIT
            or subprocess.check_output(["git", "status", "--porcelain"], cwd=reference, text=True).strip()):
        raise ContractError("The clean locked reference is required")
    if not os.environ.get("CC"):
        raise ContractError("Activate the locked toolchain before original execution")
    evidence = args.report_directory.resolve()
    if evidence.exists():
        raise ContractError("An original run must use a new report directory")
    evidence.mkdir(parents=True)
    report = {"runtime_commit": COMMIT, "case_count": len(cases), "commands": [],
              "fixture_sha256": digest(FIXTURE), "corpus_sha256": digest(CORPUS),
              "source_sha256": reference_hashes(reference), "whole_stage_complete": False,
              "free_bytes_before": shutil.disk_usage(ROOT).free}
    owned = None
    code = 1
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_standalone_logging_original_") as temporary:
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
                report["original_production_sources_sha256"] = sources
                report["original_lock_sha256"] = digest(owned / "Cargo.lock")
                fixture = owned / "teaql-runtime/examples/cpp_migration_standalone_logging.rs"
                if fixture.exists():
                    raise ContractError("The standalone observer must not replace a source")
                fixture.parent.mkdir(exist_ok=True)
                fixture.write_bytes(FIXTURE.read_bytes())
                manifest = owned / "teaql-runtime/Cargo.toml"
                report["original_manifest_sha256"] = digest(manifest)
                with manifest.open("a") as output:
                    output.write('\n[[example]]\nname = "cpp_migration_standalone_logging"\npath = "examples/cpp_migration_standalone_logging.rs"\n')
                report["augmented_manifest_sha256"] = digest(manifest)
                environment = dict(os.environ)
                overrides = {"CARGO_TARGET_DIR": str(owned / "target"), "CARGO_INCREMENTAL": "0",
                             "CARGO_PROFILE_DEV_DEBUG": "0", "CARGO_PROFILE_TEST_DEBUG": "0",
                             "CARGO_PROFILE_DEV_DEBUG_ASSERTIONS": "true",
                             "CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER": environment["CC"],
                             "TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"}
                environment.update(overrides)
                report["environment_overrides"] = overrides
                commands = [
                    ["cargo", "build", "-p", "teaql-runtime", "--example", "cpp_migration_standalone_logging", "--locked", "--offline", "-j", "4"],
                    ["cargo", "test", "-p", "teaql-runtime", "--lib", "log_formatter::diagnostic_log_tests", "--locked", "--offline", "-j", "4", "--", "--test-threads=1"],
                ]
                for index, command in enumerate(commands):
                    log = evidence / f"original_{index}.log"
                    with log.open("w") as output:
                        step = subprocess.run(command, cwd=owned, env=environment, stdout=output, stderr=subprocess.STDOUT)
                    report["commands"].append({"argv": command, "exit_code": step.returncode,
                                               "log": log.name, "log_sha256": digest(log)})
                    if step.returncode != 0:
                        raise ContractError("Original standalone command failed; inspect " + str(log))
                    if index == 1:
                        report["original_tests_passed"] = validate_tests_log(log.read_text())
                executable = owned / "target/debug/examples/cpp_migration_standalone_logging"
                report["original_binary_sha256"] = digest(executable)
                observations = {}
                for case in cases:
                    report["last_case_started"] = case["name"]
                    observations[case["name"]] = observe(executable, case, environment)
                    report["observed_case_count"] = len(observations)
                    (evidence / "partial_observations.json").write_text(json.dumps(observations, indent=2, ensure_ascii=False)+"\n")
                expected = {"schema": SCHEMA, "runtime_commit": COMMIT, "corpus_sha256": digest(CORPUS),
                            "fixture_sha256": digest(FIXTURE), "source_sha256": reference_hashes(reference),
                            "observations": observations}
                validate_expected(expected, cases)
                path = evidence / "original_observations.json"
                path.write_text(json.dumps(expected, indent=2, ensure_ascii=False)+"\n")
                report["observations_sha256"] = digest(path)
                (evidence / "partial_observations.json").unlink()
                code = 0
            finally:
                report["production_source_count"] = len(sources) if "sources" in locals() else 0
                report["production_sources_unchanged"] = ("sources" in locals()
                    and all(digest(owned/name) == wanted for name, wanted in sources.items())
                    and digest(owned/"Cargo.lock") == report["original_lock_sha256"])
                report["disposable_file_bytes"] = sum(p.stat().st_size for p in owned.rglob("*") if p.is_file())
    finally:
        report["disposable_outputs_removed"] = owned is None or not owned.exists()
        report["reference_still_clean"] = not subprocess.check_output(["git", "status", "--porcelain"], cwd=reference, text=True).strip()
        report["reference_sources_unchanged"] = reference_hashes(reference) == report["source_sha256"]
        report["exit_code"] = code
        report["free_bytes_after"] = shutil.disk_usage(ROOT).free
        (evidence / "report.json").write_text(json.dumps(report, indent=2)+"\n")
    if not all(report[name] for name in ["production_sources_unchanged", "reference_still_clean", "reference_sources_unchanged", "disposable_outputs_removed"]):
        raise ContractError("Source integrity or owned cleanup failed")
    print(json.dumps({"cases": len(cases), "original_tests": len(report["original_tests_passed"]),
                      "removed_bytes": report["disposable_file_bytes"], "exit_code": code}))
    return code


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ContractError, OSError, ValueError, subprocess.CalledProcessError) as error:
        raise SystemExit(str(error)) from error
