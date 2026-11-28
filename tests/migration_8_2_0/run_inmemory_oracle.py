#!/usr/bin/env python3
"""Observe locked Rust row execution and reclaim the isolated build after use."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tarfile
import tempfile
import time

from compare_model_json import ContractError, checked_json, equivalent

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run(candidate, evidence):
    target = checked_json((ROOT / "migration_targets.lock.json").read_text())["runtime"]
    reference = ROOT / target["reference"]
    commit = subprocess.check_output(["git", "-C", str(reference), "rev-parse", "HEAD"], text=True).strip()
    dirty = subprocess.check_output(["git", "-C", str(reference), "status", "--porcelain"], text=True).strip()
    if commit != target["commit"] or dirty:
        raise ContractError("A clean exact Rust migration reference is required")
    corpus = checked_json((HERE / "inmemory_corpus.json").read_text())
    if corpus.get("runtime_commit") != commit or not corpus.get("cases"):
        raise ContractError("The row-engine corpus belongs to another source")
    cases = corpus["cases"]
    payload = "".join(json.dumps(case["input"], ensure_ascii=False) + "\n" for case in cases)
    names = ["teaql-runtime/src/inmemory_engine.rs", "teaql-runtime/src/inmemory_engine/error.rs",
             "teaql-runtime/src/inmemory_engine/sum.rs", "teaql-core/src/value.rs",
             "teaql-core/src/expr.rs", "teaql-core/src/query.rs", "Cargo.lock"]
    source_hashes = {name: digest(reference / name) for name in names}
    report = {"scope": "Selected public row-engine qualification; not full M3 acceptance",
              "runtime_commit": commit, "case_count": len(cases), "reference_source_hashes": source_hashes,
              "fixture_sha256": digest(HERE / "original_inmemory.rs"),
              "corpus_sha256": digest(HERE / "inmemory_corpus.json"),
              "candidate_sha256": digest(candidate), "runner_sha256": digest(Path(__file__))}
    evidence.mkdir(parents=True, exist_ok=True)
    code = 1
    owned = None
    started = time.monotonic()
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_cpp_inmemory_8_2_0_") as directory:
            owned = Path(directory)
            report["owned_directory"] = str(owned)
            try:
                archive = owned / "source.tar"
                with archive.open("wb") as output:
                    subprocess.run(["git", "-C", str(reference), "archive", commit], stdout=output, check=True)
                with tarfile.open(archive) as source:
                    source.extractall(owned, filter="data")
                archive.unlink()
                fixture = owned / "teaql-runtime/examples/cpp_migration_inmemory.rs"
                if fixture.exists():
                    raise ContractError("The isolated example name must not replace source")
                fixture.parent.mkdir(exist_ok=True)
                fixture.write_bytes((HERE / "original_inmemory.rs").read_bytes())
                manifest = owned / "teaql-runtime/Cargo.toml"
                report["original_manifest_sha256"] = digest(manifest)
                with manifest.open("a") as output:
                    output.write('\n[[example]]\nname = "cpp_migration_inmemory"\npath = "examples/cpp_migration_inmemory.rs"\n')
                report["augmented_manifest_sha256"] = digest(manifest)
                environment = os.environ.copy()
                overrides = {"CARGO_TARGET_DIR": str(owned / "target"), "CARGO_INCREMENTAL": "0",
                             "CARGO_PROFILE_DEV_DEBUG": "0", "CARGO_PROFILE_TEST_DEBUG": "0",
                             "CARGO_PROFILE_TEST_DEBUG_ASSERTIONS": "true", "TEAQL_LOG_ENDPOINT": "off",
                             "CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER": os.environ.get("CC")}
                if not overrides["CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER"]:
                    raise ContractError("Activate the pinned toolchain before running the oracle")
                environment.update(overrides)
                report["environment_overrides"] = overrides
                commands = [["cargo", "build", "-p", "teaql-runtime", "--example", "cpp_migration_inmemory", "--locked", "--offline", "-j", "4"],
                            ["cargo", "test", "-p", "teaql-runtime", "--lib", "inmemory_engine", "--locked", "--offline", "-j", "4"]]
                with (evidence / "inmemory_original_build.log").open("w") as log:
                    for command in commands:
                        step = subprocess.run(command, cwd=owned, env=environment, stdout=log, stderr=subprocess.STDOUT)
                        report.setdefault("commands", []).append({"argv": command, "exit_code": step.returncode})
                        if step.returncode:
                            raise ContractError("Locked Rust row-engine build/test failed; inspect the retained log")
                results = re.findall(r"test result: ok[.] (\d+) passed", (evidence / "inmemory_original_build.log").read_text())
                if len(results) != 1 or int(results[0]) == 0:
                    raise ContractError("The original unit selection must execute nonzero tests")
                report["original_unit_tests_passed"] = int(results[0])
                binaries = {"original": owned / "target/debug/examples/cpp_migration_inmemory", "candidate": candidate}
                observations = {}
                for role, executable in binaries.items():
                    observed = subprocess.run([str(executable)], input=payload, text=True, capture_output=True, env=environment, timeout=90)
                    (evidence / f"inmemory_{role}_probe.log").write_text(observed.stderr)
                    if observed.returncode:
                        raise ContractError(f"{role} probe failed with exit {observed.returncode}")
                    output = observed.stdout.splitlines()
                    if len(output) != len(cases):
                        raise ContractError("Every original/candidate input must yield one complete observation")
                    observations[role] = [checked_json(line) for line in output]
                outcomes = [{"name": case["name"], "equal": equivalent(original, actual), "original": original, "candidate": actual}
                            for case, original, actual in zip(cases, observations["original"], observations["candidate"])]
                expected = {"schema": "teaql.cpp.inmemory_observations.v1", "runtime_commit": commit,
                            "corpus_sha256": report["corpus_sha256"], "fixture_sha256": report["fixture_sha256"],
                            "reference_source_hashes": source_hashes,
                            "observations": [{"name": case["name"], "output": value} for case, value in zip(cases, observations["original"])]}
                (evidence / "inmemory_original_observations.json").write_text(json.dumps(expected, indent=2, ensure_ascii=False) + "\n")
                (evidence / "inmemory_differential_outcomes.json").write_text(json.dumps(outcomes, indent=2, ensure_ascii=False) + "\n")
                report["matched"] = sum(outcome["equal"] for outcome in outcomes)
                report["mismatches"] = [outcome["name"] for outcome in outcomes if not outcome["equal"]]
                code = int(bool(report["mismatches"]))
            finally:
                report["production_sources_unchanged"] = all(digest(owned / name) == checksum for name, checksum in source_hashes.items())
                report["disposable_file_bytes"] = sum(path.stat().st_size for path in owned.rglob("*") if path.is_file())
    finally:
        report["seconds"] = round(time.monotonic() - started, 2)
        report["disposable_outputs_removed"] = owned is None or not owned.exists()
        report["reference_still_clean"] = not subprocess.check_output(["git", "-C", str(reference), "status", "--porcelain"], text=True).strip()
        report["reference_hashes_unchanged"] = all(digest(reference / name) == checksum for name, checksum in source_hashes.items())
        report["exit_code"] = code
        (evidence / "inmemory_differential.json").write_text(json.dumps(report, indent=2) + "\n")
    if not report.get("production_sources_unchanged") or not report["reference_still_clean"] or not report["reference_hashes_unchanged"]:
        raise ContractError("The original production source must remain unchanged")
    print(f"Original Rust tests: {report['original_unit_tests_passed']}; public row outcomes: {report['matched']}/{len(cases)}")
    print(f"Removed {report['disposable_file_bytes']} disposable file bytes")
    return code


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--record-directory", type=Path, required=True)
    arguments = parser.parse_args()
    try:
        raise SystemExit(run(arguments.cpp.resolve(), arguments.record_directory.resolve()))
    except (ContractError, OSError, subprocess.SubprocessError) as failure:
        print(f"Public in-memory oracle rejected: {failure}", file=sys.stderr)
        raise SystemExit(1)
