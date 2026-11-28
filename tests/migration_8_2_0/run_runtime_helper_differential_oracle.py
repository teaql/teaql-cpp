#!/usr/bin/env python3
"""Observe public helper derivation, adapter materialization and shared facet delegation."""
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


def corpus_inputs(path, commit):
    corpus = checked_json(path.read_text())
    if (not isinstance(corpus, dict) or set(corpus) != {"schema", "runtime_commit", "cases"}
            or corpus["schema"] != "teaql.cpp.runtime_helper_differential_corpus.v1"
            or corpus["runtime_commit"] != commit or not isinstance(corpus["cases"], list) or not corpus["cases"]):
        raise ContractError("A nonempty exact-source helper corpus is required")
    flags = {"native", "marker", "count", "field_count", "other_aggregate", "group", "having", "partition", "expression",
             "relations", "object_group", "enhancements", "root_bound", "child_bound", "include_all", "missing_relation", "missing_entity", "failure"}
    strings = {"alias", "marker_alias", "method", "operation_alias", "comment", "purpose", "local_comment", "selection_comment"}
    names = []
    for case in corpus["cases"]:
        if (not isinstance(case, dict) or set(case) != {"name", "input"} or not isinstance(case["name"], str)
                or not case["name"].strip() or not isinstance(case["input"], dict)):
            raise ContractError("Every helper input requires a distinct named object")
        data = case["input"]
        if (set(data) - flags - strings - {"action", "nested"}
                or not isinstance(data.get("action", "count"), str)
                or data.get("action", "count") not in {"count", "exact", "adapters", "facets"}
                or any(type(value) is not bool for key, value in data.items() if key in flags)
                or any(not isinstance(value, str) for key, value in data.items() if key in strings)
                or ("nested" in data and (type(data["nested"]) is not int or not 0 <= data["nested"] <= 2))):
            raise ContractError("Helper input types and bounded facet depth must be explicit")
        names.append(case["name"])
    if len(names) != len(set(names)):
        raise ContractError("Helper case names must be unique")
    return corpus["cases"]


def run(candidate, evidence):
    target = checked_json((ROOT / "migration_targets.lock.json").read_text())["runtime"]
    reference = ROOT / target["reference"]
    commit = subprocess.check_output(["git", "-C", str(reference), "rev-parse", "HEAD"], text=True).strip()
    dirty = subprocess.check_output(["git", "-C", str(reference), "status", "--porcelain"], text=True).strip()
    if commit != target["commit"] or dirty:
        raise ContractError("A clean locked Rust reference is required")
    cases = corpus_inputs(HERE / "runtime_helper_differential_corpus.json", commit)
    if not candidate.is_file():
        raise ContractError("Compile and successfully link the candidate first")
    if evidence.exists() and any(evidence.iterdir()):
        raise ContractError("Use a fresh evidence directory; retain previous outcomes")
    evidence.mkdir(parents=True, exist_ok=True)
    payload = "".join(json.dumps(case["input"], ensure_ascii=False) + "\n" for case in cases)
    sources = ["teaql-core/src/request_tree.rs", "teaql-core/src/request_intent.rs", "teaql-core/src/request.rs",
               "teaql-core/src/query.rs", "teaql-core/src/expr.rs", "teaql-runtime/src/generated_support.rs", "Cargo.lock"]
    hashes = {name: digest(reference / name) for name in sources}
    previous = checked_json((ROOT / "measurements/migration/2026_11_23_rust_8_2_0/runtime_helper_source_freeze.json").read_text())
    candidate_sources = [*previous["production_sha256"], "tests/migration_8_2_0/runtime_helper_probe.cpp"]
    report = {"schema": "teaql.cpp.runtime_helper_differential_qualification.v1", "scope": "Public PurposedSelectQuery derivation, request-adapter materialization and shared facet delegation; recorder provider only, not SQLite execution or full helper parity",
              "runtime_commit": commit, "case_count": len(cases), "reference_source_hashes": hashes,
              "candidate_source_hashes": {name: digest(ROOT / name) for name in candidate_sources},
              "corpus_sha256": digest(HERE / "runtime_helper_differential_corpus.json"), "fixture_sha256": digest(HERE / "original_runtime_helper.rs"),
              "original_tests_passed": 0, "matched": 0, "mismatches": [], "runner_sha256": digest(Path(__file__)), "candidate_sha256": digest(candidate), "whole_stage_complete": False}
    code, owned = 1, None
    started = time.monotonic()
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_cpp_runtime_helper_differential_8_2_0_") as directory:
            owned = Path(directory)
            report["owned_directory"] = str(owned)
            try:
                archive = owned / "source.tar"
                with archive.open("wb") as output:
                    subprocess.run(["git", "-C", str(reference), "archive", commit], stdout=output, check=True)
                with tarfile.open(archive) as source:
                    source.extractall(owned, filter="data")
                archive.unlink()
                fixture = owned / "teaql-provider-sqlite/examples/cpp_migration_runtime_helper.rs"
                if fixture.exists():
                    raise ContractError("The observer must not replace upstream source")
                fixture.parent.mkdir(exist_ok=True)
                fixture.write_bytes((HERE / "original_runtime_helper.rs").read_bytes())
                manifest = owned / "teaql-provider-sqlite/Cargo.toml"
                report["original_manifest_sha256"] = digest(manifest)
                with manifest.open("a") as output:
                    output.write('\n[[example]]\nname = "cpp_migration_runtime_helper"\npath = "examples/cpp_migration_runtime_helper.rs"\n')
                report["augmented_manifest_sha256"] = digest(manifest)
                env = os.environ.copy()
                overrides = {"CARGO_TARGET_DIR": str(owned / "target"), "CARGO_INCREMENTAL": "0", "CARGO_PROFILE_DEV_DEBUG": "0",
                             "CARGO_PROFILE_TEST_DEBUG": "0", "CARGO_PROFILE_TEST_DEBUG_ASSERTIONS": "true",
                             "CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER": os.environ.get("CC")}
                if not overrides["CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER"]:
                    raise ContractError("Activate the pinned toolchain first")
                env.update(overrides)
                report["environment_overrides"] = overrides
                selections = [("build", ["cargo", "build", "-p", "teaql-provider-sqlite", "--example", "cpp_migration_runtime_helper", "--locked", "--offline", "-j", "4"])]
                selections.append(("requested_list_count_tests::", ["cargo", "test", "-p", "teaql-runtime", "--lib", "requested_list_count_tests::", "--locked", "--offline", "-j", "4"]))
                report["commands"] = []
                for index, (selector, argv) in enumerate(selections):
                    logfile = evidence / f"original_{index}.log"
                    with logfile.open("w") as log:
                        step = subprocess.run(argv, cwd=owned, env=env, stdout=log, stderr=subprocess.STDOUT)
                    command = {"argv": argv, "exit_code": step.returncode, "log": logfile.name}
                    report["commands"].append(command)
                    if step.returncode:
                        raise ContractError(f"Original {selector} failed; inspect {logfile}")
                    if selector != "build":
                        counts = re.findall(r"test result: ok[.] (\d+) passed", logfile.read_text())
                        if len(counts) != 1 or int(counts[0]) == 0:
                            raise ContractError("Original tests must execute a nonempty selection")
                        command["tests_passed"] = int(counts[0])
                report["original_tests_passed"] = sum(c.get("tests_passed", 0) for c in report["commands"])
                observations = {}
                for role, executable in {"original": owned / "target/debug/examples/cpp_migration_runtime_helper", "candidate": candidate}.items():
                    observed = subprocess.run([str(executable)], input=payload, text=True, capture_output=True, env=env, timeout=90)
                    (evidence / f"{role}.stderr.log").write_text(observed.stderr)
                    if observed.returncode or len(observed.stdout.splitlines()) != len(cases):
                        (evidence / f"{role}_partial.jsonl").write_text(observed.stdout)
                    if observed.returncode or len(observed.stdout.splitlines()) != len(cases):
                        raise ContractError(f"{role} must emit one complete observation per input")
                    observations[role] = [checked_json(line) for line in observed.stdout.splitlines()]
                expected = {"schema": "teaql.cpp.runtime_helper_differential_observations.v1", "runtime_commit": commit,
                            "corpus_sha256": report["corpus_sha256"], "fixture_sha256": report["fixture_sha256"],
                            "reference_source_hashes": hashes,
                            "observations": [{"name": case["name"], "output": value} for case, value in zip(cases, observations["original"])]}
                (evidence / "original_observations.json").write_text(json.dumps(expected, indent=2, ensure_ascii=False) + "\n")
                report["original_observations_sha256"] = digest(evidence / "original_observations.json")
                mismatches = [{"name": case["name"], "original": original, "candidate": actual}
                              for case, original, actual in zip(cases, observations["original"], observations["candidate"]) if not equivalent(original, actual)]
                (evidence / "mismatches.json").write_text(json.dumps(mismatches, indent=2, ensure_ascii=False) + "\n")
                report["error_inputs"] = sum("error" in o for o in observations["original"])
                report["successful_request_inputs"] = sum("error" not in o for o in observations["original"])
                report["matched"] = len(cases) - len(mismatches)
                report["mismatches"] = [m["name"] for m in mismatches]
                code = int(bool(mismatches))
            finally:
                report["production_sources_unchanged"] = all(digest(owned / name) == checksum for name, checksum in hashes.items())
                report["disposable_file_bytes"] = sum(p.stat().st_size for p in owned.rglob("*") if p.is_file())
    finally:
        report["seconds"] = round(time.monotonic() - started, 2)
        report["disposable_outputs_removed"] = owned is None or not owned.exists()
        report["reference_still_clean"] = not subprocess.check_output(["git", "-C", str(reference), "status", "--porcelain"], text=True).strip()
        report["reference_hashes_unchanged"] = all(digest(reference / name) == checksum for name, checksum in hashes.items())
        report["exit_code"] = code
        (evidence / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    if not report.get("production_sources_unchanged") or not report["reference_still_clean"] or not report["reference_hashes_unchanged"]:
        raise ContractError("Original production source changed")
    print(f"Original selected tests: {report['original_tests_passed']}; runtime-helper observations: {report['matched']}/{len(cases)}")
    print(f"Removed {report['disposable_file_bytes']} disposable file bytes")
    return code


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--record-directory", type=Path, required=True)
    args = parser.parse_args()
    try:
        raise SystemExit(run(args.cpp.resolve(), args.record_directory.resolve()))
    except (ContractError, OSError, subprocess.SubprocessError) as failure:
        print(f"QueryRequest oracle rejected: {failure}", file=sys.stderr)
        raise SystemExit(1)
