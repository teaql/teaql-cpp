#!/usr/bin/env python3
"""Observe the unchanged locked symbol module without a disposable Cargo workspace."""
import argparse
import gzip
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

import indexed_symbols_inputs as c


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--record-directory", type=Path, required=True)
    args = parser.parse_args()
    evidence = args.record_directory.resolve()
    c.require(not evidence.exists(), "Completed original symbol evidence is immutable")
    c.require(shutil.disk_usage(c.ROOT).free > 256 * 1024**2, "Provide owned probe output space")
    c.require(subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=c.REFERENCE, text=True).strip() == c.COMMIT
              and not subprocess.check_output(["git", "status", "--porcelain"], cwd=c.REFERENCE, text=True),
              "Use the exact clean locked Rust reference")
    corpus = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    probe = c.ROOT / "tests/parity/indexed_symbols_8_2_0_original.rs"
    producer = c.ROOT / "tests/migration_8_2_0/indexed_symbols_inputs.py"
    sources = {name: c.digest(c.REFERENCE / name) for name in c.SOURCES}
    sysroot = subprocess.check_output(["rustc", "--print", "sysroot"], text=True).strip()
    rustc = (Path(sysroot) / "bin/rustc").resolve()
    version = subprocess.check_output([str(rustc), "--version", "--verbose"], text=True)
    evidence.mkdir(parents=True)
    report = {"schema": "teaql.cpp.indexed_symbols_original.v1", "runtime_commit": c.COMMIT,
              "corpus_sha256": c.digest(c.CORPUS), "source_sha256": sources,
              "probe_sha256": c.digest(probe), "fixture_producer_sha256": c.digest(producer),
              "rustc": str(rustc), "rustc_sha256": c.digest(rustc), "rustc_version": version,
              "runner_sha256": c.digest(Path(__file__)), "whole_stage_complete": False}
    code = 1
    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_indexed_symbols_original_") as directory:
            owned = Path(directory)
            report["owned_directory"] = str(owned)
            fixture = owned / "cases.rs"
            fixture.write_text(c.rust_fixture(corpus))
            source = owned / "main.rs"
            module = c.literal(str(c.REFERENCE / "teaql-core/src/symbol.rs"), "rust")
            source.write_text("#[path=" + module + "]\nmod symbol;\n" + probe.read_text())
            binary = owned / "probe"
            environment = dict(os.environ, TEAQL_SYMBOL_CASES=str(fixture))
            command = [str(rustc), "--edition=2024", "-C", "opt-level=0", "-C", "debuginfo=0",
                       "-C", "debug-assertions=yes", str(source), "-o", str(binary)]
            report["build_command"] = command
            with (evidence / "build.log").open("w") as log:
                build = subprocess.run(command, env=environment, stdout=log, stderr=subprocess.STDOUT)
            report["build_exit_code"] = build.returncode
            c.require(build.returncode == 0, "Original symbol compilation failed")
            report["binary_sha256"] = c.digest(binary)
            run = subprocess.run([str(binary)], capture_output=True, text=True)
            report["run_command"] = [str(binary)]
            report["run_exit_code"] = run.returncode
            (evidence / "stderr.log").write_text(run.stderr)
            c.require(run.returncode == 0, "Original symbol execution failed")
            observations = [c.strict_json(line) for line in run.stdout.splitlines()]
            from indexed_symbols_contract import validate_observations
            validate_observations(observations, corpus)
            (evidence / "stdout.ndjson.gz").write_bytes(gzip.compress(run.stdout.encode(), mtime=0))
            (evidence / "observations.json.gz").write_bytes(gzip.compress(json.dumps(observations, ensure_ascii=False).encode(), mtime=0))
            (evidence / "cases.rs.gz").write_bytes(gzip.compress(fixture.read_bytes(), mtime=0))
            (evidence / "main.rs.gz").write_bytes(gzip.compress(source.read_bytes(), mtime=0))
            report["observed_dictionaries"] = len(observations)
            report["disposable_file_bytes"] = sum(path.stat().st_size for path in owned.rglob("*") if path.is_file())
            report["sources_unchanged"] = all(c.digest(c.REFERENCE / name) == checksum for name, checksum in sources.items())
            c.require(report["sources_unchanged"], "Original module/source inputs changed")
        report["owned_directory_removed"] = not owned.exists()
        c.require(report["owned_directory_removed"], "Original owned outputs remain")
        code = 0
    except BaseException as error:
        report["error"] = str(error)
        raise
    finally:
        report["owned_directory_removed"] = owned is not None and not owned.exists()
        report["exit_code"] = code
        report["status"] = "passed" if code == 0 else "failed"
        report["artifacts"] = {path.name: c.digest(path) for path in evidence.iterdir() if path.is_file()}
        (evidence / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({"observed_dictionaries": report["observed_dictionaries"], "owned_directory_removed": True}))


if __name__ == "__main__":
    main()
