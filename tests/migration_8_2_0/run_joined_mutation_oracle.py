#!/usr/bin/env python3
"""Observe locked joined writes in an owned Rust tree without changing its sources."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile

import joined_mutation_contract as c


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report-directory", type=Path, required=True)
    args = parser.parse_args()
    report_directory = args.report_directory.resolve()
    c.require(not report_directory.exists(), "Keep each original receipt immutable")
    c.require(bool(os.environ.get("CC")), "Activate the locked local toolchain first")
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    reference = c.ROOT / ".reference/teaql_rs_8_2_0"

    def git(*arguments):
        return subprocess.check_output(["git", "-C", str(reference), *arguments], text=True).strip()

    c.require(git("rev-parse", "HEAD") == c.COMMIT and not git("status", "--porcelain"),
              "The original must be the exact clean locked Rust reference")
    report_directory.mkdir(parents=True)
    retained = {"contract.py": Path(c.__file__), "runner.py": Path(__file__),
                "basis.rs": c.BASIS, "extension.rs": c.FIXTURE, "corpus.json": c.CORPUS}
    for name, source in retained.items():
        shutil.copyfile(source, report_directory / name)
    composed = c.fixture_source()
    (report_directory / "composed.rs").write_text(composed)
    report = {"schema": "teaql.cpp.joined_mutation_original_run.v1", "runtime_commit": c.COMMIT,
              "source_sha256": c.reference_hashes(), "case_count": len(cases), "commands": [],
              "input_sha256": {name: c.digest(report_directory / name) for name in [*retained, "composed.rs"]},
              "initial_free_bytes": shutil.disk_usage(c.ROOT).free}
    owned_path = None
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_joined_write_original_") as owned:
            owned_path = Path(owned)
            report["owned_directory"] = owned
            archive = owned_path / "original.tar"
            with archive.open("wb") as output:
                subprocess.run(["git", "-C", str(reference), "archive", c.COMMIT], stdout=output, check=True)
            with tarfile.open(archive) as source:
                source.extractall(owned_path, filter="data")
            archive.unlink()
            original_sources = {str(path.relative_to(owned_path)): c.digest(path)
                                for path in owned_path.rglob("*.rs")}
            report["original_source_count"] = len(original_sources)
            report["original_source_sha256"] = original_sources
            lock_digest = c.digest(owned_path / "Cargo.lock")
            try:
                observer = owned_path / "teaql-provider-sqlite/examples/cpp_joined_mutation.rs"
                c.require(not observer.exists(), "The observer cannot replace original source")
                observer.parent.mkdir(exist_ok=True)
                observer.write_text(composed)
                manifest = owned_path / "teaql-provider-sqlite/Cargo.toml"
                report["original_manifest_sha256"] = c.digest(manifest)
                with manifest.open("a") as output:
                    output.write('\n[[example]]\nname = "cpp_joined_mutation"\npath = "examples/cpp_joined_mutation.rs"\n')
                report["augmented_manifest_sha256"] = c.digest(manifest)
                env = dict(os.environ)
                overrides = {"CARGO_TARGET_DIR": str(owned_path / "target"), "CARGO_INCREMENTAL": "0",
                    "CARGO_PROFILE_DEV_DEBUG": "0", "CARGO_PROFILE_DEV_DEBUG_ASSERTIONS": "true",
                    "CARGO_PROFILE_TEST_DEBUG": "0", "CARGO_PROFILE_TEST_DEBUG_ASSERTIONS": "true",
                    "CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER": env["CC"],
                    "TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"}
                env.update(overrides)
                report["environment_overrides"] = overrides
                commands = [(["cargo", "build", "-p", "teaql-provider-sqlite", "--example", "cpp_joined_mutation"], None),
                            (["cargo", "test", "-p", "teaql-provider-sqlite", "--lib", "inheritance_tests::"], 10)]
                for index, (command, count) in enumerate(commands):
                    command += ["--locked", "--offline", "-j", "4"]
                    log = report_directory / f"original_{index}.log"
                    with log.open("w") as output:
                        completed = subprocess.run(command, cwd=owned_path, env=env, stdout=output, stderr=subprocess.STDOUT)
                    report["commands"].append({"command": command, "exit_code": completed.returncode,
                                               "log": log.name, "log_sha256": c.digest(log)})
                    c.require(completed.returncode == 0, "Original command failed; inspect " + str(log))
                    if count is not None:
                        match = re.search(r"test result: ok\. (\d+) passed; 0 failed; 0 ignored", log.read_text())
                        c.require(match is not None and int(match.group(1)) == count,
                                  "The exact original test selection is required")
                        report["original_tests_passed"] = count
                executable = owned_path / "target/debug/examples/cpp_joined_mutation"
                observations = c.observe(executable, cases, env, original=True)
                record = {"schema": c.SCHEMA, "runtime_commit": c.COMMIT,
                          "corpus_sha256": c.digest(c.CORPUS), "fixture_sha256": c.fixture_digest(),
                          "basis_sha256": c.digest(c.BASIS), "extension_sha256": c.digest(c.FIXTURE),
                          "source_sha256": c.reference_hashes(), "observations": observations}
                destination = report_directory / "observations.json"
                destination.write_text(json.dumps(record, ensure_ascii=False, indent=2) + "\n")
                c.validate_expected(record, cases)
                report["observations_sha256"] = c.digest(destination)
                report["binary_sha256"] = c.digest(executable)
                report["exit_code"] = 0
            finally:
                report["original_sources_unchanged"] = all(c.digest(owned_path / name) == value
                                                           for name, value in original_sources.items())
                report["lock_unchanged"] = c.digest(owned_path / "Cargo.lock") == lock_digest
                report["disposable_file_bytes"] = sum(path.stat().st_size for path in owned_path.rglob("*") if path.is_file())
                report["reference_still_clean"] = not git("status", "--porcelain")
                report["reference_sources_unchanged"] = c.same(report["source_sha256"], c.reference_hashes())
    finally:
        report["disposable_outputs_removed"] = owned_path is None or not owned_path.exists()
        report["final_free_bytes"] = shutil.disk_usage(c.ROOT).free
        report["exit_code"] = report.get("exit_code", 1)
        (report_directory / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    c.require(all(report.get(name) is True for name in ["original_sources_unchanged", "lock_unchanged",
              "reference_still_clean", "reference_sources_unchanged", "disposable_outputs_removed"]),
              "Original integrity or owned-output cleanup failed")
    print(json.dumps({"cases": len(cases), "original_tests": report["original_tests_passed"],
                      "removed_bytes": report["disposable_file_bytes"]}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("Original joined mutation rejected: " + str(error)) from error
