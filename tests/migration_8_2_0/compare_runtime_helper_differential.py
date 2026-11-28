#!/usr/bin/env python3
"""Compare public helper derivation, adapter and facet observations with locked Rust."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

from compare_model_json import ContractError, checked_json, equivalent
from run_runtime_helper_differential_oracle import corpus_inputs

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def validate(expected, cases, commit, corpus_hash, fixture_hash):
    if (not isinstance(expected, dict)
            or expected.get("schema") != "teaql.cpp.runtime_helper_differential_observations.v1"
            or expected.get("runtime_commit") != commit
            or expected.get("corpus_sha256") != corpus_hash
            or expected.get("fixture_sha256") != fixture_hash):
        raise ContractError("Original request observations do not belong to these exact inputs")
    observations = expected.get("observations")
    if not isinstance(observations, list) or len(observations) != len(cases):
        raise ContractError("The complete ordered plan corpus is required")
    for case, observation in zip(cases, observations):
        if (not isinstance(observation, dict) or set(observation) != {"name", "output"}
                or observation["name"] != case["name"] or not isinstance(observation["output"], dict)):
            raise ContractError("Original observations must preserve every case identity")
    return [item["output"] for item in observations]


def compare(binary, expected_path):
    lock = checked_json((ROOT / "migration_targets.lock.json").read_text())["runtime"]
    expected = checked_json(expected_path.read_text())
    cases = corpus_inputs(HERE / "runtime_helper_differential_corpus.json", lock["commit"])
    outcomes = validate(expected, cases, lock["commit"], digest(HERE / "runtime_helper_differential_corpus.json"), digest(HERE / "original_runtime_helper.rs"))
    receipt = checked_json((expected_path.parent / "report.json").read_text())
    if (receipt.get("schema") != "teaql.cpp.runtime_helper_differential_qualification.v1"
            or type(receipt.get("exit_code")) is not int or receipt["exit_code"] != 0
            or receipt.get("runtime_commit") != lock["commit"]
            or receipt.get("original_observations_sha256") != digest(expected_path)
            or receipt.get("matched") != len(cases) or receipt.get("mismatches") != []
            or receipt.get("production_sources_unchanged") is not True
            or receipt.get("reference_hashes_unchanged") is not True):
        raise ContractError("A successful original qualification must bind the retained outcomes")
    reference = ROOT / lock["reference"]
    if (subprocess.check_output(["git", "-C", str(reference), "rev-parse", "HEAD"], text=True).strip() != lock["commit"]
            or subprocess.check_output(["git", "-C", str(reference), "status", "--porcelain"], text=True).strip()):
        raise ContractError("The locked reference must remain clean")
    if not isinstance(expected.get("reference_source_hashes"), dict) or not expected["reference_source_hashes"]:
        raise ContractError("Reference hashes are required")
    for name, checksum in expected["reference_source_hashes"].items():
        if not isinstance(name, str) or name.startswith("/") or ".." in Path(name).parts or digest(reference / name) != checksum:
            raise ContractError("Reference source changed")
    payload = "".join(json.dumps(case["input"], ensure_ascii=False) + "\n" for case in cases)
    observed = subprocess.run([str(binary)], input=payload, text=True, capture_output=True, timeout=90)
    if observed.returncode or len(observed.stdout.splitlines()) != len(cases):
        raise ContractError("Every plan input must produce one complete successful probe record")
    actual = [checked_json(line) for line in observed.stdout.splitlines()]
    failed = [case["name"] for case, original, current in zip(cases, outcomes, actual) if not equivalent(original, current)]
    if failed:
        raise ContractError(f"SQL outcome mismatches: {failed[:12]}")
    print(f"Public runtime-helper outcomes matched: {len(cases)}/{len(cases)}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    try:
        compare(args.cpp.resolve(), args.expected.resolve())
    except (ContractError, OSError, subprocess.SubprocessError) as failure:
        print(f"Runtime helper comparison rejected: {failure}", file=sys.stderr)
        raise SystemExit(1)
