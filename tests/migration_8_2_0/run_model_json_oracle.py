#!/usr/bin/env python3
"""Build a locked public-API Rust oracle, compare JSON, then reclaim its outputs.

Source scripts/toolchains/activate.sh before invoking this development gate.
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time

from compare_model_json import ContractError, checked_json

ROOT = Path(__file__).resolve().parents[2]


def identities(text):
    output = set()
    for block in text.split("[[package]]")[1:]:
        pairs = re.findall(r'^(name|version|source|checksum) = ("[^"\n]*")$', block, re.M)
        fields = {key: json.loads(value) for key, value in pairs}
        if len(fields) != len(pairs) or not all(key in fields for key in ("name", "version")):
            raise ContractError("Invalid Cargo package identity")
        identity = tuple(fields.get(key) for key in ("name", "version", "source", "checksum"))
        if identity in output:
            raise ContractError("Duplicate Cargo package identity")
        output.add(identity)
    if not output:
        raise ContractError("A nonempty Cargo package identity set is required")
    return output


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def run(cpp, evidence):
    target = checked_json((ROOT / "migration_targets.lock.json").read_text())["runtime"]
    reference = ROOT / target["reference"]
    commit = subprocess.check_output(["git", "-C", str(reference), "rev-parse", "HEAD"], text=True).strip()
    dirty = subprocess.check_output(["git", "-C", str(reference), "status", "--porcelain"], text=True).strip()
    if commit != target["commit"] or dirty:
        raise ContractError("The public API oracle requires the clean exact reference")
    fixture = Path(__file__).with_name("original_model_json.rs")
    corpus = Path(__file__).with_name("model_json_corpus.json")
    evidence.mkdir(parents=True, exist_ok=True)
    report = {
        "scope": "Public model-owned JSON round trips and structured errors; not full migration acceptance",
        "commit": commit,
        "fixture_sha256": digest(fixture),
        "corpus_sha256": digest(corpus),
        "reference_lock_sha256": digest(reference / "Cargo.lock"),
        "candidate_binary_sha256": digest(cpp),
        "comparison_sha256": digest(Path(__file__).with_name("compare_model_json.py")),
        "runner_sha256": digest(Path(__file__)),
        "reference_source_hashes": {str(path.relative_to(reference)): digest(path) for path in sorted((reference / "teaql-runtime/src/entity_json").glob("*.rs"))},
    }
    exit_code = 1
    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_cpp_model_json_oracle_") as directory:
            owned = Path(directory)
            try:
                (owned / "src").mkdir()
                shutil.copyfile(fixture, owned / "src/main.rs")
                shutil.copyfile(reference / "Cargo.lock", owned / "Cargo.lock")
                manifest = '[package]\nname = "teaql-model-json-oracle"\nversion = "0.0.0"\nedition = "2024"\n\n[workspace]\n\n[dependencies]\n'
                for name in ("teaql-core", "teaql-runtime", "teaql-macros"):
                    manifest += f'{name} = {{ path = "{reference / name}" }}\n'
                manifest += 'chrono = "=0.4.45"\nserde_json = "=1.0.150"\n'
                (owned / "Cargo.toml").write_text(manifest)
                report["manifest"] = manifest
                env = os.environ.copy()
                overrides = {"CARGO_TARGET_DIR": str(owned / "target"), "CARGO_INCREMENTAL": "0", "CARGO_PROFILE_DEV_DEBUG": "0", "TEAQL_LOG_ENDPOINT": "off", "CC": shutil.which("clang"), "CXX": shutil.which("clang++"), "CARGO_TARGET_X86_64_UNKNOWN_LINUX_GNU_LINKER": shutil.which("clang")}
                if any(value is None for value in overrides.values()):
                    raise ContractError("Activate the locked development toolchain first")
                env.update(overrides)
                report["environment_overrides"] = overrides
                with (evidence / "model_json_oracle_build.log").open("w") as log:
                    # Metadata prunes workspace membership while retaining locked versions.
                    # generate-lockfile would resolve fresh versions and is unsuitable here.
                    metadata = subprocess.run(["cargo", "metadata", "--offline", "--format-version", "1", "--manifest-path", str(owned / "Cargo.toml")], env=env, cwd=owned, stdout=subprocess.DEVNULL, stderr=log)
                    if metadata.returncode:
                        raise ContractError("Isolated dependency metadata failed")
                    expected = identities((reference / "Cargo.lock").read_text())
                    actual = {identity for identity in identities((owned / "Cargo.lock").read_text()) if identity[0] != "teaql-model-json-oracle"}
                    if not actual or not actual.issubset(expected):
                        raise ContractError("Isolated dependencies drifted from the reference lock")
                    report.update(dependency_versions_equal_reference=True, isolated_lock_sha256=digest(owned / "Cargo.lock"))
                    command = ["cargo", "build", "--manifest-path", str(owned / "Cargo.toml"), "--locked", "--offline", "-j", "4"]
                    start = time.monotonic()
                    built = subprocess.run(command, env=env, cwd=owned, stdout=log, stderr=subprocess.STDOUT)
                    report.update(build_command=command, build_exit_code=built.returncode, build_seconds=round(time.monotonic() - start, 2))
                if built.returncode:
                    raise ContractError("Original oracle build failed; inspect the compact build log")
                command = [sys.executable, str(Path(__file__).with_name("compare_model_json.py")), "--cases", str(corpus), "--rust", str(owned / "target/debug/teaql-model-json-oracle"), "--cpp", str(cpp), "--record", str(evidence / "model_json_differential_outcomes.json")]
                with (evidence / "model_json_differential.log").open("w") as log:
                    compared = subprocess.run(command, env=env, cwd=owned, stdout=log, stderr=subprocess.STDOUT)
                report.update(compare_command=command, compare_exit_code=compared.returncode)
                exit_code = compared.returncode
            finally:
                report["disposable_file_bytes"] = sum(path.stat().st_size for path in owned.rglob("*") if path.is_file())
    finally:
        report["disposable_outputs_removed"] = owned is None or not owned.exists()
        report["source_worktree_clean"] = not subprocess.check_output(["git", "-C", str(reference), "status", "--porcelain"], text=True).strip()
        report["reference_source_hashes_unchanged"] = all(digest(reference / name) == value for name, value in report["reference_source_hashes"].items())
        (evidence / "model_json_differential.json").write_text(json.dumps(report, indent=2) + "\n")
    if not report["source_worktree_clean"] or not report["reference_source_hashes_unchanged"]:
        raise ContractError("The oracle changed its reference")
    return exit_code


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--record-directory", type=Path, required=True)
    arguments = parser.parse_args()
    return run(arguments.cpp.resolve(), arguments.record_directory.resolve())


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ContractError, OSError) as failure:
        print(f"Model JSON oracle rejected: {failure}", file=sys.stderr)
        raise SystemExit(1)
