"""Locked 8.2.0 runtime diagnostics; no historical output normalization."""
import argparse
import copy
import gzip
import hashlib
from itertools import product
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from stream_capture_decision_contract import ContractError, same, strict_json

ROOT = Path(__file__).resolve().parents[2]
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
CORPUS = ROOT / "tests/parity/runtime_state_debug_corpus_8_2_0.json"
FIXTURE = ROOT / "tests/parity/runtime_state_debug_8_2_0_original.rs"


def require(value, message):
    if not value:
        raise ContractError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def canonical_cases():
    names = ["loaded", "bound", "row", "active", "copy", "action", "tag"]
    actions = ["none", "set", "delete", "set_delete", "delete_set", "pop", "clear",
               "commit", "mark_delete", "read_original", "recover"]
    tags = ["none", "Academy", "College", "TrainingAcademy"]
    inputs = [dict(zip(names, values), dynamic=True)
              for values in product(range(3), *([[False, True]] * 4), actions, tags)]
    inputs += [dict(loaded=0, bound=False, row=row, active=active, copy=copy,
                    action=action, tag=tag, dynamic=False)
               for row, active, copy, action, tag in product(
                   [False, True], [False, True], [False, True],
                   ["none", "read_original", "recover"], tags)]
    return [{"name": f"state_debug_{index}", "input": value} for index, value in enumerate(inputs)]


def validate_corpus(value):
    require(same(value, {"schema": "teaql.cpp.runtime_state_debug_corpus.v1",
                        "runtime_commit": COMMIT, "cases": canonical_cases()}),
            "The complete runtime-state diagnostic corpus is required")
    return value["cases"]


def reference_hashes():
    reference = ROOT / ".reference/teaql_rs_8_2_0"
    names = subprocess.check_output(["git", "-C", str(reference), "ls-files", "*.rs", "Cargo.lock",
                                     "**/Cargo.lock", "Cargo.toml", "**/Cargo.toml"], text=True).splitlines()
    return {name: digest(reference / name) for name in names}


def validate_results(values, cases):
    fields = {"before", "after", "pretty", "changes", "pretty_changes", "copy_after",
              "school_hint", "academy_hint"}
    require(type(values) is list and len(values) == len(cases), "Incomplete diagnostic observations")
    for value, case in zip(values, cases):
        require(type(value) is dict and set(value) == fields, "Malformed diagnostic observation")
        for name in fields - {"copy_after", "school_hint", "academy_hint"}:
            require(type(value[name]) is str and value[name], "Missing raw diagnostic text")
        require(value["before"].startswith("EntityRuntimeState {") and
                value["after"].startswith("EntityRuntimeState {") and
                value["pretty"].startswith("EntityRuntimeState {\n"), "Unexpected diagnostic carrier")
        require((type(value["copy_after"]) is str) if case["input"]["copy"] else
                value["copy_after"] is None, "Clone diagnostic presence differs")
        tag = case["input"]["tag"]
        require(value["school_hint"] == (tag if tag in {"Academy", "College"} else None)
                and value["academy_hint"] == (tag if tag == "TrainingAcademy" else None),
                "Diagnostic observation changed a view's semantic identity")
    return values


def validate_expected(value, cases):
    require(type(value) is dict and set(value) == {"schema", "runtime_commit", "corpus_sha256",
            "fixture_sha256", "source_sha256", "observations"}, "Malformed diagnostic receipt")
    require(value["schema"] == "teaql.cpp.runtime_state_debug_observations.v1"
            and value["runtime_commit"] == COMMIT and value["corpus_sha256"] == digest(CORPUS)
            and value["fixture_sha256"] == digest(FIXTURE)
            and same(value["source_sha256"], reference_hashes()), "Diagnostic provenance differs")
    return validate_results(value["observations"], cases)


def read_expected(path, cases):
    return validate_expected(strict_json(gzip.decompress(Path(path).read_bytes()).decode()), cases)


def compare(expected, actual):
    require(same(expected, actual), "Complete runtime-state diagnostics differ")


def observe(executable, cases):
    environment = dict(os.environ, TEAQL_LOG_ENDPOINT="off", TEAQL_TELEMETRY_ENABLED="false")
    with tempfile.TemporaryDirectory(prefix="teaql_runtime_state_debug_observer_") as temporary:
        result = subprocess.run([str(Path(executable).resolve())], cwd=temporary,
            input="".join(json.dumps(case["input"]) + "\n" for case in cases),
            capture_output=True, text=True, env=environment, timeout=120)
    require(result.returncode == 0 and not result.stderr, "Diagnostic observer failed")
    return validate_results([strict_json(line) for line in result.stdout.splitlines()], cases)


def controls(record, cases):
    count = 0

    def rejected(function):
        nonlocal count
        try:
            function()
        except ContractError:
            count += 1
        else:
            raise ContractError("Diagnostic corruption was accepted")

    corpus = strict_json(CORPUS.read_text())
    for key in ["schema", "runtime_commit", "cases"]:
        bad = copy.deepcopy(corpus)
        bad[key] = None
        rejected(lambda: validate_corpus(bad))
    for key in record:
        bad = copy.deepcopy(record)
        bad[key] = None
        rejected(lambda: validate_expected(bad, cases))
    for field, value in [("after", None), ("pretty", ""), ("copy_after", "unexpected"),
                         ("school_hint", 1), ("academy_hint", "wrong"), ("extra", True)]:
        bad = copy.deepcopy(record["observations"])
        bad[0][field] = value
        rejected(lambda: validate_results(bad, cases))
    for field in ["before", "after", "pretty", "changes", "pretty_changes"]:
        bad = copy.deepcopy(record["observations"])
        bad[0][field] += " altered"
        rejected(lambda: compare(record["observations"], bad))
    for value in ['{"duplicate":1,"duplicate":2}', '{"x":NaN}', '{"x":Infinity}']:
        rejected(lambda: strict_json(value))
    with tempfile.TemporaryDirectory(prefix="teaql_runtime_state_debug_controls_") as directory:
        owned = Path(directory)
        stamp = owned / "executed"
        executable = owned / "candidate"
        executable.write_text("#!/bin/sh\ntouch '" + str(stamp) + "'\n")
        executable.chmod(0o700)
        bad = copy.deepcopy(record)
        bad["runtime_commit"] = "wrong"
        invalid = owned / "invalid.json.gz"
        invalid.write_bytes(gzip.compress(json.dumps(bad).encode(), mtime=0))
        result = subprocess.run([sys.executable, *(["-O"] if sys.flags.optimize else []),
            str(Path(__file__)), "--cpp", str(executable), "--expected", str(invalid)],
            capture_output=True, text=True)
        require(result.returncode != 0 and not stamp.exists(), "Invalid provenance started the candidate")
    require(not owned.exists(), "Diagnostic control directory survives")
    return count


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=Path, required=True)
    parser.add_argument("--cpp", type=Path)
    parser.add_argument("--mode", choices=["compare", "controls"], default="compare")
    args = parser.parse_args()
    cases = validate_corpus(strict_json(CORPUS.read_text()))
    record = strict_json(gzip.decompress(args.expected.read_bytes()).decode())
    expected = validate_expected(record, cases)
    if args.mode == "compare":
        require(args.cpp is not None, "A current diagnostic executable is required")
        compare(expected, observe(args.cpp, cases))
        print(json.dumps({"matched": len(cases), "optimized": bool(sys.flags.optimize)}))
    else:
        count = controls(record, cases)
        print(json.dumps({"valid_observations": len(cases), "imported_corruptions_rejected": count,
                          "invalid_provenance_blocked_before_execution": True,
                          "optimized": bool(sys.flags.optimize)}))


if __name__ == "__main__":
    try:
        main()
    except (ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("Runtime diagnostics rejected: " + str(error)) from error
