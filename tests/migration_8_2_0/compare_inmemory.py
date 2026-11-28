#!/usr/bin/env python3
"""Replay exact-source 8.2.0 public row observations with strict typed outputs."""

import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

from compare_model_json import ContractError, checked_json, equivalent

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
CASE_COUNT = 1114
CODES = {"MEMORY_SUM_NON_NUMERIC", "MEMORY_SUM_MIXED_NUMERIC_DOMAINS", "MEMORY_SUM_NON_FINITE",
         "MEMORY_SUM_OVERFLOW", "MEMORY_SUM_PRECISION_LOSS"}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def validate_cases(document, commit):
    if not isinstance(document, dict) or set(document) != {"schema", "runtime_commit", "cases"} or document["schema"] != "teaql.cpp.inmemory_corpus.v1" or document["runtime_commit"] != commit:
        raise ContractError("Unknown public row corpus identity")
    cases = document["cases"]
    if not isinstance(cases, list) or len(cases) != CASE_COUNT:
        raise ContractError("The complete public row corpus is required")
    names = set()
    for case in cases:
        if not isinstance(case, dict) or set(case) != {"name", "input"}:
            raise ContractError("Invalid public row case shape")
        name = case["name"]
        if not isinstance(name, str) or not name.strip() or name in names:
            raise ContractError("Unique nonempty row case names are required")
        names.add(name)
        input = case["input"]
        if not isinstance(input, dict) or input.get("op") not in ("query", "eval"):
            raise ContractError("Unknown public row operation")
        if input["op"] == "query":
            if set(input) != {"op", "query", "rows"} or not isinstance(input["query"], dict) or not isinstance(input["rows"], list):
                raise ContractError("Invalid row query envelope")
        elif set(input) != {"op", "expr", "row"} or not isinstance(input["expr"], dict) or not isinstance(input["row"], list):
            raise ContractError("Invalid expression envelope")
    return cases


def validate_output(value, operation):
    if not isinstance(value, dict):
        raise ContractError("A row observation must be an object")
    if operation == "eval":
        if set(value) != {"eval", "value"} or type(value["eval"]) is not bool or not isinstance(value["value"], str):
            raise ContractError("Invalid typed expression observation")
        return value
    if type(value.get("ok")) is not bool:
        raise ContractError("A query outcome needs an explicit Boolean result")
    if value["ok"]:
        if set(value) != {"ok", "rows", "metadata"} or not isinstance(value["rows"], list):
            raise ContractError("Invalid successful row observation")
        for row in value["rows"]:
            if not isinstance(row, list):
                raise ContractError("A returned row must retain its ordered fields")
            names = set()
            for pair in row:
                if not isinstance(pair, list) or len(pair) != 2 or not all(isinstance(item, str) for item in pair) or pair[0] in names:
                    raise ContractError("A field needs a unique name and a typed Debug value")
                names.add(pair[0])
        metadata = value["metadata"]
        if not isinstance(metadata, dict) or set(metadata) != {"backend", "result_count", "query", "timestamps_ordered", "default_auxiliary"}:
            raise ContractError("Invalid memory execution metadata")
        if metadata["backend"] != "memory" or type(metadata["result_count"]) is not int or metadata["result_count"] != len(value["rows"]) or any(metadata[name] is not True for name in ("query", "timestamps_ordered", "default_auxiliary")):
            raise ContractError("Memory metadata must describe the complete final result")
    else:
        error = value.get("error")
        if set(value) != {"ok", "error"} or not isinstance(error, dict) or set(error) != {"code", "field", "alias", "display"}:
            raise ContractError("Invalid structured aggregate error")
        if any(not isinstance(item, str) for item in error.values()) or error["code"] not in CODES:
            raise ContractError("Unknown aggregate error code")
        if error["display"] != f'{error["code"]}: SUM({error["field"]}) AS {error["alias"]}':
            raise ContractError("Aggregate errors must retain only field/alias identities")
    return value


def validate_expected(document, cases, commit, corpus_sha256):
    required = {"schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "reference_source_hashes", "observations"}
    if not isinstance(document, dict) or set(document) != required or document["schema"] != "teaql.cpp.inmemory_observations.v1" or document["runtime_commit"] != commit or document["corpus_sha256"] != corpus_sha256 or document["fixture_sha256"] != digest(HERE / "original_inmemory.rs"):
        raise ContractError("Original observations must bind this exact corpus, fixture and reference")
    hashes = document["reference_source_hashes"]
    required_sources = {"teaql-runtime/src/inmemory_engine.rs", "teaql-runtime/src/inmemory_engine/error.rs", "teaql-runtime/src/inmemory_engine/sum.rs", "teaql-core/src/value.rs", "teaql-core/src/expr.rs", "teaql-core/src/query.rs", "Cargo.lock"}
    if not isinstance(hashes, dict) or set(hashes) != required_sources or any(not isinstance(checksum, str) or len(checksum) != 64 or any(char not in "0123456789abcdef" for char in checksum) for checksum in hashes.values()):
        raise ContractError("Every original source identity is required")
    observations = document["observations"]
    if not isinstance(observations, list) or len(observations) != len(cases):
        raise ContractError("The original selection must cover every input")
    outputs = []
    for case, observation in zip(cases, observations):
        if not isinstance(observation, dict) or set(observation) != {"name", "output"} or observation["name"] != case["name"]:
            raise ContractError("The original selection must retain corpus order and identity")
        outputs.append(validate_output(observation["output"], case["input"]["op"]))
    return outputs


def compare(cases, original, candidate):
    if len(original) != len(cases) or len(candidate) != len(cases):
        raise ContractError("Every original/candidate input needs one outcome")
    outcomes = []
    for case, expected, actual in zip(cases, original, candidate):
        validate_output(expected, case["input"]["op"])
        validate_output(actual, case["input"]["op"])
        outcomes.append({"name": case["name"], "equal": equivalent(expected, actual)})
    return outcomes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    parser.add_argument("--record", type=Path)
    arguments = parser.parse_args()
    target = checked_json((ROOT / "migration_targets.lock.json").read_text())["runtime"]
    corpus = HERE / "inmemory_corpus.json"
    cases = validate_cases(checked_json(corpus.read_text()), target["commit"])
    expected_document = checked_json(arguments.expected.read_text())
    original = validate_expected(expected_document, cases, target["commit"], digest(corpus))
    reference = ROOT / target["reference"]
    if reference.is_dir():
        if any(digest(reference / name) != checksum for name, checksum in expected_document["reference_source_hashes"].items()):
            raise ContractError("Retained observations do not match the locked source checkout")
    payload = "".join(json.dumps(case["input"], ensure_ascii=False) + "\n" for case in cases)
    step = subprocess.run([str(arguments.cpp.resolve())], input=payload, text=True, capture_output=True, timeout=90)
    if step.returncode:
        raise ContractError(f"Candidate row probe failed with exit {step.returncode}")
    candidate = [checked_json(line) for line in step.stdout.splitlines()]
    outcomes = compare(cases, original, candidate)
    failures = [item["name"] for item in outcomes if not item["equal"]]
    report = {"runtime_commit": target["commit"], "case_count": len(cases), "matched": len(cases) - len(failures),
              "mismatches": failures, "corpus_sha256": digest(corpus), "expected_sha256": digest(arguments.expected),
              "candidate_sha256": digest(arguments.cpp), "comparison_sha256": digest(Path(__file__)),
              "outcomes": outcomes}
    if arguments.record:
        arguments.record.write_text(json.dumps(report, indent=2) + "\n")
    print(f"Public in-memory 8.2.0: {report['matched']}/{len(cases)} typed observations match")
    if failures:
        print("Mismatched cases: " + ", ".join(failures[:20]))
    return int(bool(failures))


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ContractError, OSError, subprocess.SubprocessError) as failure:
        print(f"Public in-memory comparison rejected: {failure}", file=sys.stderr)
        raise SystemExit(1)
