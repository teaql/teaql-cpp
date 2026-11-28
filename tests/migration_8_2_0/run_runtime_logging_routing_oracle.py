#!/usr/bin/env python3
"""Collect locked public SQL/audit routing observations, with optional candidate comparison."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tarfile
import tempfile
import time

from runtime_logging_routing_contract import COMMIT, HERE, ROOT, SCHEMA, ContractError, corpus_inputs, digest, equivalent, observe, validate_expected, validate_original_test_log
from compare_runtime_logging_context import observation_match


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path)
    parser.add_argument("--collect-only", action="store_true")
    parser.add_argument("--corpus", type=Path, required=True)
    parser.add_argument("--report-directory", type=Path, required=True)
    args = parser.parse_args()
    if (args.cpp is None) == (not args.collect_only):
        parser.error("Select exactly one of --cpp and --collect-only")
    evidence = args.report_directory.resolve()
    evidence.mkdir(parents=True, exist_ok=True)
    corpus_path = args.corpus.resolve()
    corpus = corpus_inputs(corpus_path)
    reference = ROOT / ".reference/teaql_rs_8_2_0"
    current = subprocess.check_output(["git", "-C", str(reference), "rev-parse", "HEAD"], text=True).strip()
    clean = subprocess.check_output(["git", "-C", str(reference), "status", "--porcelain"], text=True).strip()
    if current != COMMIT or clean:
        raise ContractError("The original must be the clean detached locked source")
    source = "teaql-runtime/src/runtime_logging.rs"
    checksum = digest(reference / source)
    report = {"runtime_commit": COMMIT, "case_count": len(corpus["cases"]), "corpus_sha256": digest(corpus_path),
              "fixture_sha256": digest(HERE / "original_runtime_logging_routing.rs"), "source_sha256": checksum,
              "candidate_sha256": digest(args.cpp.resolve()) if args.cpp else None, "candidate_comparison_pending": args.collect_only, "commands": [], "whole_stage_complete": False}
    started = time.monotonic()
    owned = None
    code = 1
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_runtime_logging_original_8_2_0_") as directory:
            owned = Path(directory)
            report["owned_directory"] = str(owned)
            try:
                archive = owned / "source.tar"
                with archive.open("wb") as output:
                    subprocess.run(["git", "-C", str(reference), "archive", COMMIT], stdout=output, check=True)
                with tarfile.open(archive) as incoming:
                    incoming.extractall(owned, filter="data")
                archive.unlink()
                fixture = owned / "teaql-runtime/examples/cpp_migration_runtime_logging_routing.rs"
                if fixture.exists():
                    raise ContractError("The observer must not replace an existing source")
                fixture.parent.mkdir(exist_ok=True)
                fixture.write_bytes((HERE / "original_runtime_logging_routing.rs").read_bytes())
                manifest = owned / "teaql-runtime/Cargo.toml"
                report["original_manifest_sha256"] = digest(manifest)
                with manifest.open("a") as output:
                    output.write('\n[[example]]\nname = "cpp_migration_runtime_logging_routing"\npath = "examples/cpp_migration_runtime_logging_routing.rs"\n')
                report["augmented_manifest_sha256"] = digest(manifest)
                if not os.environ.get("CC"):
                    raise ContractError("Activate the locked toolchain first")
                env = os.environ.copy()
                overrides = {"CARGO_TARGET_DIR": str(owned / "target"), "CARGO_INCREMENTAL": "0", "CARGO_PROFILE_DEV_DEBUG": "0",
                             "CARGO_PROFILE_TEST_DEBUG": "0", "CARGO_PROFILE_TEST_DEBUG_ASSERTIONS": "true",
                             "CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER": env["CC"], "TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"}
                env.update(overrides)
                report["environment_overrides"] = overrides
                commands = [
                    ["cargo", "build", "-p", "teaql-runtime", "--example", "cpp_migration_runtime_logging_routing", "--locked", "--offline", "-j", "4"],
                    ["cargo", "test", "-p", "teaql-runtime", "--lib", "runtime_logging::", "--locked", "--offline", "-j", "4", "--", "--test-threads=1"],
                ]
                for index, argv in enumerate(commands):
                    logfile = evidence / f"original_{index}.log"
                    with logfile.open("w") as output:
                        step = subprocess.run(argv, cwd=owned, env=env, stdout=output, stderr=subprocess.STDOUT)
                    report["commands"].append({"argv": argv, "exit_code": step.returncode, "log": logfile.name})
                    if step.returncode:
                        raise ContractError(f"Original logger command failed; inspect {logfile}")
                    if "test" in argv:
                        report["original_tests_passed"] = len(validate_original_test_log(logfile.read_text(), step.returncode))
                observations = {}
                original = owned / "target/debug/examples/cpp_migration_runtime_logging_routing"
                mismatches = []
                boundaries = []
                for case in corpus["cases"]:
                    report["last_case_started"] = case["name"]
                    value = observe(original, case, env)
                    observations[case["name"]] = value
                    report["original_observed_case_count"] = len(observations)
                    actual = observe(args.cpp.resolve(), case, env) if args.cpp else None
                    if args.cpp:
                        match = observation_match(actual, value)
                        if match is None:
                            mismatches.append({"name": case["name"], "original": value, "candidate": actual})
                        elif match != "exact":
                            boundaries.append({"name": case["name"], "boundary": match})
                    (evidence / "partial_observations.json").write_text(json.dumps({"complete": False,
                        "runtime_commit": COMMIT, "observations": observations}, indent=2, ensure_ascii=False) + "\n")
                expected = {"schema": SCHEMA, "runtime_commit": COMMIT, "corpus_sha256": digest(corpus_path),
                            "fixture_sha256": digest(HERE / "original_runtime_logging_routing.rs"), "source_sha256": checksum,
                            "observations": observations}
                validate_expected(expected, corpus, corpus_path)
                (evidence / "original_observations.json").write_text(json.dumps(expected, indent=2, ensure_ascii=False) + "\n")
                (evidence / "partial_observations.json").unlink(missing_ok=True)
                (evidence / "mismatches.json").write_text(json.dumps(mismatches, indent=2, ensure_ascii=False) + "\n")
                report["observations_sha256"] = digest(evidence / "original_observations.json")
                report["matched"] = len(corpus["cases"]) - len(mismatches) if args.cpp else None
                report["scope_boundaries"] = boundaries if args.cpp else None
                report["exact_matches"] = report["matched"] - len(boundaries) if args.cpp else None
                report["mismatches"] = [item["name"] for item in mismatches]
                code = int(bool(mismatches))
            finally:
                report["production_source_unchanged"] = digest(owned / source) == checksum
                report["disposable_file_bytes"] = sum(path.stat().st_size for path in owned.rglob("*") if path.is_file())
    finally:
        report["seconds"] = round(time.monotonic() - started, 2)
        report["disposable_outputs_removed"] = owned is None or not owned.exists()
        report["reference_still_clean"] = not subprocess.check_output(["git", "-C", str(reference), "status", "--porcelain"], text=True).strip()
        report["reference_source_unchanged"] = digest(reference / source) == checksum
        report["exit_code"] = code
        (evidence / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    if not report["production_source_unchanged"] or not report["reference_still_clean"] or not report["reference_source_unchanged"]:
        raise ContractError("Original RuntimeLogger source changed")
    print(f"Original SQL/audit routing cases: {report['case_count']}; candidate comparison pending: {args.collect_only}; removed {report['disposable_file_bytes']} disposable file bytes")
    return code


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ContractError, OSError, ValueError, subprocess.CalledProcessError) as error:
        raise SystemExit(str(error)) from error
