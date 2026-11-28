#!/usr/bin/env python3
"""Execute the locked original public formatter and reclaim owned Rust outputs."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile

import human_sql_formatter_contract as c


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report-directory", type=Path, required=True)
    args = parser.parse_args()
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    reference = c.ROOT/".reference/teaql_rs_8_2_0"
    def git(*arguments):
        return subprocess.check_output(["git", "-C", str(reference), *arguments], text=True).strip()
    c.require(git("rev-parse", "HEAD") == c.COMMIT and not git("status", "--porcelain"),
              "The clean exact Rust reference is required")
    c.require(os.environ.get("CC"), "Activate the locked tools before original execution")
    evidence = args.report_directory.resolve()
    c.require(not evidence.exists(), "Preserve the existing original formatter execution")
    c.require(shutil.disk_usage(c.ROOT).free > 5*1024**3, "The owned original build needs free space")
    evidence.mkdir(parents=True)
    report = {"runtime_commit": c.COMMIT, "case_count": len(cases), "commands": [],
              "fixture_sha256": c.digest(c.FIXTURE), "corpus_sha256": c.digest(c.CORPUS),
              "source_sha256": c.reference_hashes(), "runner_sha256": c.digest(Path(__file__)),
              "contract_sha256": c.digest(Path(c.__file__)), "whole_stage_complete": False,
              "free_bytes_before": shutil.disk_usage(c.ROOT).free}
    report["rustc_version"] = subprocess.check_output(["rustc", "--version", "--verbose"], text=True)
    report["cargo_version"] = subprocess.check_output(["cargo", "--version"], text=True).strip()
    code = 1
    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_human_sql_formatter_original_") as directory:
            owned = Path(directory)
            report["owned_directory"] = str(owned)
            sources = {}
            try:
                archive = owned/"source.tar"
                with archive.open("wb") as output:
                    subprocess.run(["git", "archive", c.COMMIT], cwd=reference, stdout=output, check=True)
                with tarfile.open(archive) as source:
                    source.extractall(owned, filter="data")
                archive.unlink()
                sources = {str(path.relative_to(owned)): c.digest(path) for path in owned.rglob("*.rs")}
                report["original_production_sources_sha256"] = sources
                report["original_lock_sha256"] = c.digest(owned/"Cargo.lock")
                fixture = owned/"teaql-runtime/examples/cpp_human_sql_formatter.rs"
                c.require(not fixture.exists(), "The observer cannot replace an original source")
                fixture.parent.mkdir(exist_ok=True)
                fixture.write_bytes(c.FIXTURE.read_bytes())
                manifest = owned/"teaql-runtime/Cargo.toml"
                report["original_manifest_sha256"] = c.digest(manifest)
                with manifest.open("a") as output:
                    output.write('\n[[example]]\nname = "cpp_human_sql_formatter"\npath = "examples/cpp_human_sql_formatter.rs"\n')
                report["augmented_manifest_sha256"] = c.digest(manifest)
                env = dict(os.environ)
                overrides = {"CARGO_TARGET_DIR": str(owned/"target"), "CARGO_INCREMENTAL": "0",
                    "CARGO_PROFILE_DEV_DEBUG": "0", "CARGO_PROFILE_DEV_DEBUG_ASSERTIONS": "true",
                    "CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER": env["CC"]}
                env.update(overrides)
                report["environment_overrides"] = overrides
                command = ["cargo", "build", "-p", "teaql-runtime", "--example", "cpp_human_sql_formatter",
                           "--locked", "--offline", "-j", "4"]
                log = evidence/"build.log"
                with log.open("w") as output:
                    step = subprocess.run(command, cwd=owned, env=env, stdout=output, stderr=subprocess.STDOUT)
                report["commands"].append({"argv": command, "exit_code": step.returncode,
                    "log_sha256": c.digest(log)})
                c.require(step.returncode == 0, "Original formatter build failed; inspect "+str(log))
                executable = owned/"target/debug/examples/cpp_human_sql_formatter"
                report["binary_sha256"] = c.digest(executable)
                expected = {"schema": c.SCHEMA, "runtime_commit": c.COMMIT,
                    "corpus_sha256": c.digest(c.CORPUS), "fixture_sha256": c.digest(c.FIXTURE),
                    "source_sha256": c.reference_hashes(), "observations": c.observe(executable, cases, env)}
                c.validate_expected(expected, cases)
                path = evidence/"observations.json"
                path.write_text(json.dumps(expected, ensure_ascii=False, indent=2)+"\n")
                report["observations_sha256"] = c.digest(path)
                code = 0
            finally:
                report["production_source_count"] = len(sources)
                report["production_sources_unchanged"] = bool(sources) and all(c.digest(owned/name) == sha for name, sha in sources.items())
                report["lock_unchanged"] = c.digest(owned/"Cargo.lock") == report["original_lock_sha256"] if sources else False
                report["disposable_file_bytes"] = sum(path.stat().st_size for path in owned.rglob("*") if path.is_file())
    finally:
        report["disposable_outputs_removed"] = owned is None or not owned.exists()
        report["reference_still_clean"] = not git("status", "--porcelain")
        report["reference_sources_unchanged"] = c.reference_hashes() == report["source_sha256"]
        report["exit_code"] = code
        report["free_bytes_after"] = shutil.disk_usage(c.ROOT).free
        (evidence/"report.json").write_text(json.dumps(report, indent=2)+"\n")
    c.require(all(report.get(key) is True for key in ["production_sources_unchanged", "lock_unchanged",
              "disposable_outputs_removed", "reference_still_clean", "reference_sources_unchanged"]),
              "Original source integrity or owned cleanup failed")
    print(json.dumps({"cases": len(cases), "exit_code": code, "removed_bytes": report["disposable_file_bytes"]}))
    return code


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (c.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("Original human SQL formatter rejected: "+str(error)) from error
