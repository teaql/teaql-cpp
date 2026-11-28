#!/usr/bin/env python3
"""Qualify the boundary gate and foreign-record normalization without asserts."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from runtime_logging_boundary_contract import HERE, ContractError, checked_json, corpus_inputs, validate_expected
from runtime_logging_contract import normalize_content


def rejected(callback):
    try:
        callback()
    except ContractError:
        return
    raise ContractError("An invalid boundary contract was admitted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    path = HERE / "runtime_logging_boundary_corpus.json"
    corpus = corpus_inputs(path)
    expected = checked_json(args.expected.read_text())
    validate_expected(expected, corpus, path)
    for value in [{}, [], None, False, 7, "external"]:
        line = json.dumps({"runtime": value, "timestamp": "2024-01-01T00:00:00.000Z"}) + "\n"
        if normalize_content(line) != line:
            raise ContractError("Foreign runtime fields must remain unchanged")
    for value in [{}, [], None, False, 7]:
        line = json.dumps({"runtime": "cpp", "timestamp": value}) + "\n"
        if normalize_content(line) != line:
            raise ContractError("Non-event timestamps must remain unchanged")
    line = '{"runtime":"external","runtime":"cpp","timestamp":"2024-01-01T00:00:00.000Z"}\n'
    if normalize_content(line) != line:
        raise ContractError("Duplicate event keys cannot be normalized away")
    event = '{"runtime":"cpp","timestamp":"2024-01-01T00:00:00.000Z","nested":{"runtime":"rust","timestamp":"2024-01-01T00:00:00.000Z"}}\n'
    normalized = checked_json(normalize_content(event))
    if (normalized["runtime"] != "<runtime>" or normalized["timestamp"] != "<timestamp>"
            or normalized["nested"] != {"runtime": "rust", "timestamp": "2024-01-01T00:00:00.000Z"}):
        raise ContractError("Business values cannot be normalized")
    invalid = []
    for key in ["schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "source_sha256"]:
        bad = copy.deepcopy(expected)
        bad[key] = "invalid"
        invalid.append(bad)
    for mode in ["missing", "foreign", "bool", "path"]:
        bad = copy.deepcopy(expected)
        name = corpus["cases"][0]["name"]
        if mode == "missing":
            del bad["observations"][name]
        elif mode == "foreign":
            bad["observations"]["foreign"] = bad["observations"].pop(name)
        elif mode == "bool":
            bad["observations"][name]["result"]["ok"] = 1
        else:
            bad["observations"][name]["result"]["path"] = "/outside"
        invalid.append(bad)
    for bad in invalid:
        rejected(lambda: validate_expected(bad, corpus, path))
    flags = ["-O"] if sys.flags.optimize else []
    endpoints = ["$ROOT", "file:$ROOT", "file:$ROOT/child/..", "file:$ROOT/%2e", "file:$ROOT/child/%2e%2e",
                 "../outside", "/outside/events.log", "file:/outside/events.log", "file:$ROOT/%2e%2e/outside", "$ROOT/../outside"]
    with tempfile.TemporaryDirectory(prefix="teaql_logger_boundary_controls_") as directory:
        incoming = Path(directory) / "input.json"
        for endpoint in endpoints:
            bad = copy.deepcopy(corpus)
            bad["cases"][0]["input"]["environment"]["TEAQL_LOG_ENDPOINT"] = endpoint
            incoming.write_text(json.dumps(bad))
            rejected(lambda: corpus_inputs(incoming))
        receipt = Path(directory) / "expected.json"
        receipt.write_text(json.dumps(invalid[0]))
        completed = subprocess.run([sys.executable, *flags, str(HERE / "compare_runtime_logging_boundary.py"),
            "--cpp", str(Path(directory) / "never_execute"), "--expected", str(receipt)], capture_output=True, text=True)
        if completed.returncode == 0 or "complete exact-source corpus" not in completed.stderr:
            raise ContractError("A corrupt receipt must fail before probe execution")
        completed = subprocess.run([sys.executable, *flags, str(HERE / "run_runtime_logging_boundary_oracle.py"),
            "--cpp", str(Path(directory) / "never_execute"), "--corpus", str(incoming),
            "--report-directory", str(Path(directory) / "owned_report")], capture_output=True, text=True)
        if completed.returncode == 0 or "owned" not in completed.stderr or "cargo" in completed.stdout:
            raise ContractError("Unsafe input must fail before compiling an oracle")
    print(f"Logger boundary controls: {len(invalid)} receipts, {len(endpoints)} destinations, 13 normalization and 2 CLI checks")


if __name__ == "__main__":
    main()
