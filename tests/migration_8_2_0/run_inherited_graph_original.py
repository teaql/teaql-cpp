"""Collect shared generated graph observations in an owned locked-source tree."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile

import inherited_graph_contract as c


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report-directory", type=Path, required=True)
    args = parser.parse_args()
    destination = args.report_directory.resolve()
    c.require(not destination.exists(), "Original receipts are immutable")
    c.require(bool(os.environ.get("CC")), "Activate the pinned toolchain first")
    reference = c.ROOT / ".reference/teaql_rs_8_2_0"

    def git(*arguments):
        return subprocess.check_output(["git", "-C", str(reference), *arguments], text=True).strip()

    c.require(git("rev-parse", "HEAD") == c.COMMIT and not git("status", "--porcelain"),
              "The exact clean reference is required")
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    hashes = c.reference_hashes()
    destination.mkdir(parents=True)
    for source in [Path(__file__), Path(c.__file__), c.CORPUS, c.FIXTURE]:
        shutil.copyfile(source, destination / source.name)
    report = {"schema": "teaql.cpp.inherited_graph_original_run.v1", "runtime_commit": c.COMMIT,
              "source_sha256": hashes, "fixture_sha256": c.digest(c.FIXTURE), "corpus_sha256": c.digest(c.CORPUS), "commands": [], "initial_free_bytes": shutil.disk_usage(c.ROOT).free}
    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_inherited_graph_original_") as temporary:
            owned = Path(temporary)
            report["owned_directory"] = str(owned)
            archive = owned / "source.tar"
            with archive.open("wb") as output:
                subprocess.run(["git", "-C", str(reference), "archive", c.COMMIT], stdout=output, check=True)
            with tarfile.open(archive) as source:
                source.extractall(owned, filter="data")
            archive.unlink()
            try:
                probe = owned / "probe"
                (probe / "src").mkdir(parents=True)
                manifest = (owned / "examples/inheritance-save/Cargo.toml").read_text()
                manifest = manifest.replace('path = "lib"', 'path = "../examples/inheritance-save/lib"')
                manifest = manifest.replace('path = "../../teaql-', 'path = "../teaql-')
                native_dependency = 'rusqlite = { version = "0.41.1", features = ["bundled"] }'
                c.require(manifest.count(native_dependency) == 1, "The original SQLite dependency differs")
                manifest = manifest.replace(native_dependency, "").replace(
                    "[dependencies]\n", "[dependencies]\n" + native_dependency + "\n")
                (probe / "Cargo.toml").write_text(manifest)
                shutil.copyfile(owned / "examples/inheritance-save/Cargo.lock", probe / "Cargo.lock")
                shutil.copyfile(c.FIXTURE, probe / "src/main.rs")
                lock_hash = c.digest(probe / "Cargo.lock")
                environment = dict(os.environ)
                environment.update({"CARGO_TARGET_DIR": str(owned / "target"), "CARGO_INCREMENTAL": "0",
                    "CARGO_PROFILE_DEV_DEBUG": "0", "CARGO_PROFILE_DEV_DEBUG_ASSERTIONS": "true",
                    "CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER": environment["CC"],
                    "TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false",
                    "TEAQL_OWNED_GRAPH_INTENT_REPORT": str(owned / "intent.ndjson")})
                report["environment_overrides"] = {key: value for key, value in environment.items()
                                                    if key.startswith("CARGO_")}
                command = ["cargo", "build", "--manifest-path", str(probe / "Cargo.toml"),
                           "--locked", "--offline", "-j", "4"]
                build_log = destination / "build.log"
                with build_log.open("w") as output:
                    result = subprocess.run(command, cwd=owned, env=environment,
                                            stdout=output, stderr=subprocess.STDOUT)
                report["commands"].append({"command": command, "exit_code": result.returncode})
                c.require(result.returncode == 0, "Original graph observer compilation failed")
                binary = owned / "target/debug/inheritance-save-example"
                report["binary_sha256"] = c.digest(binary)
                report["probe_lock_unchanged"] = c.digest(probe / "Cargo.lock") == lock_hash
                c.require(report["probe_lock_unchanged"], "Probe lock changed")
                command = [str(binary)]
                result = subprocess.run(command, cwd=owned, env=environment, text=True, capture_output=True,
                    input="".join(json.dumps(case["input"]) + "\n" for case in cases), timeout=180)
                (destination / "stdout.ndjson").write_text(result.stdout)
                (destination / "stderr.log").write_text(result.stderr)
                if (owned / "intent.ndjson").exists():
                    shutil.copyfile(owned / "intent.ndjson", destination / "intent.ndjson")
                report["commands"].append({"command": command, "exit_code": result.returncode})
                c.require(result.returncode == 0, "Original graph execution failed")
                report["diagnostic_scope"] = c.validate_original_stderr(result.stderr, cases)
                c.require(c.digest(c.FIXTURE) == report["fixture_sha256"] == c.digest(probe / "src/main.rs")
                          and c.digest(c.CORPUS) == report["corpus_sha256"], "Observer inputs changed during execution")
                observations = c.validate_results([c.strict_json(line) for line in result.stdout.splitlines()], cases, source_model=True)
                receipt = {"schema": "teaql.cpp.inherited_graph_observations.v1", "runtime_commit": c.COMMIT,
                           "corpus_sha256": c.digest(c.CORPUS), "fixture_sha256": c.digest(c.FIXTURE),
                           "source_sha256": hashes, "observations": observations}
                (destination / "observations.json").write_text(json.dumps(receipt, indent=2) + "\n")
                report.update(exit_code=0, workflows=len(cases), save_observations=sum(map(len, observations)),
                              binary_sha256=c.digest(binary), probe_lock_unchanged=c.digest(probe / "Cargo.lock") == lock_hash)
                c.require(report["probe_lock_unchanged"], "Probe lock changed")
            finally:
                report["original_inputs_unchanged"] = all(c.digest(owned / name) == value for name, value in hashes.items())
                report["disposable_file_bytes"] = sum(path.stat().st_size for path in owned.rglob("*") if path.is_file())
    finally:
        report["disposable_outputs_removed"] = owned is None or not owned.exists()
        report["reference_still_clean"] = not git("status", "--porcelain")
        report["exit_code"] = report.get("exit_code", 1)
        report["final_free_bytes"] = shutil.disk_usage(c.ROOT).free
        (destination / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    c.require(all(report.get(key) is True for key in ["original_inputs_unchanged", "probe_lock_unchanged",
              "disposable_outputs_removed", "reference_still_clean"]), "Original integrity or cleanup failed")
    print(json.dumps({key: report[key] for key in ["workflows", "save_observations", "disposable_file_bytes"]}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("Original inherited graph rejected: " + str(error)) from error
