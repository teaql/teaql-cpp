#!/usr/bin/env python3
"""Verify typed routing admission and corruption rejection without assert."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from runtime_logging_routing_contract import HERE, ContractError, checked_json, corpus_inputs, equivalent, validate_expected


def rejected(callback):
    try:
        callback()
    except ContractError:
        return
    raise ContractError("A corrupted routing contract was admitted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    path = HERE / "runtime_logging_routing_corpus.json"
    corpus = corpus_inputs(path)
    expected = validate_expected(checked_json(args.expected.read_text()), corpus, path)
    name = corpus["cases"][0]["name"]
    receipts = []
    for key in ["schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "source_sha256"]:
        bad = copy.deepcopy(expected)
        bad[key] = "corrupt"
        receipts.append(bad)
    for mode in ["missing", "foreign", "result", "ok", "count", "unified", "trace", "diagnostic", "identity", "attribute", "custom", "files", "file_kind", "file_content", "escape"]:
        bad = copy.deepcopy(expected)
        value = bad["observations"][name]
        result = value["result"]
        if mode == "missing":
            del bad["observations"][name]
        elif mode == "foreign":
            bad["observations"]["foreign"] = bad["observations"].pop(name)
        elif mode == "result":
            value["result"] = []
        elif mode == "ok":
            result["ok"] = 1
        elif mode == "count":
            result["log_count"] = True
        elif mode == "unified":
            result["unified"] = False
        elif mode == "trace":
            result["unified"][0][0]["kind"] = 0
        elif mode == "diagnostic":
            result["diagnostics"] = {}
        elif mode == "identity":
            result["diagnostics"][0]["trace_id"] = []
        elif mode == "attribute":
            result["diagnostics"][0]["attributes"]["teaql.sql.elapsed_us"] = True
        elif mode == "custom":
            result["custom"] = [{"field": "name", "value": "value", "masked": 1, "truncated": False}]
        elif mode == "files":
            value["files"] = False
        elif mode == "file_kind":
            value["files"]["runtime.log"]["kind"] = []
        elif mode == "file_content":
            value["files"]["runtime.log"]["content"] = False
        else:
            value["files"]["../outside"] = {"kind": "directory"}
        receipts.append(bad)
    for bad in receipts:
        rejected(lambda: validate_expected(bad, corpus, path))
    corpora = []
    for mode in ["schema", "commit", "empty", "bound", "duplicate", "input", "root", "flag", "mode", "format", "outcome", "operation", "operation_bound", "setup", "environment", "extra"]:
        bad = copy.deepcopy(corpus)
        case = bad["cases"][0]
        if mode == "schema":
            bad["schema"] = "corrupt"
        elif mode == "commit":
            bad["runtime_commit"] = "branch"
        elif mode == "empty":
            bad["cases"] = []
        elif mode == "bound":
            bad["cases"] *= 4
        elif mode == "duplicate":
            bad["cases"][1]["name"] = case["name"]
        elif mode == "input":
            case["input"] = []
        elif mode == "root":
            case["input"]["working_directory"] = "../outside"
        elif mode == "flag":
            case["input"]["debug"] = 1
        elif mode in {"mode", "format", "outcome"}:
            case["input"][mode] = []
        elif mode == "operation":
            case["input"]["operation"] = True
        elif mode == "operation_bound":
            case["input"]["operation"] = 7
        elif mode == "setup":
            case["setup"] = [{"kind": "symlink", "path": "escape", "target": "../outside"}]
        elif mode == "environment":
            case["process_environment"] = {"PATH": "/outside"}
        else:
            case["input"]["foreign"] = True
        corpora.append(bad)
    with tempfile.TemporaryDirectory(prefix="teaql_log_routing_controls_") as directory:
        incoming = Path(directory) / "input.json"
        for bad in corpora:
            incoming.write_text(json.dumps(bad))
            rejected(lambda: corpus_inputs(incoming))
        receipt = Path(directory) / "expected.json"
        receipt.write_text(json.dumps(receipts[0]))
        flags = ["-O"] if sys.flags.optimize else []
        completed = subprocess.run([sys.executable, *flags, str(HERE / "compare_runtime_logging_routing.py"),
            "--cpp", str(Path(directory) / "never_execute"), "--expected", str(receipt)], capture_output=True, text=True)
        if completed.returncode == 0 or "complete exact-source" not in completed.stderr:
            raise ContractError("The CLI must reject corruption before candidate execution")
    if equivalent(True, 1) or equivalent(1, 1.0):
        raise ContractError("Typed diagnostic values cannot be substituted")
    print(f"Routing controls: {len(receipts)} receipts, {len(corpora)} corpora, 1 CLI and 2 typed comparisons")


if __name__ == "__main__":
    main()
