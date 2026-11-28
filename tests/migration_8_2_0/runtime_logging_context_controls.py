#!/usr/bin/env python3
"""Reject corrupted constructor corpora and receipts under ordinary and -O Python."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from compare_runtime_logging_context import TELEMETRY_BOUNDARY, TELEMETRY_NOTICE, observation_match
from runtime_logging_context_contract import HERE, ContractError, checked_json, corpus_inputs, equivalent, validate_expected


def rejected(operation):
    try:
        operation()
    except ContractError:
        return
    raise ContractError("A corrupted acceptance input was admitted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    path = HERE / "runtime_logging_context_corpus.json"
    corpus = corpus_inputs(path)
    expected = validate_expected(checked_json(args.expected.read_text()), corpus, path)
    name = corpus["cases"][0]["name"]
    invalid_receipts = []
    for field in ["schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "source_sha256"]:
        bad = copy.deepcopy(expected)
        bad[field] = "corrupt"
        invalid_receipts.append(bad)
    for mode in ["missing", "foreign", "steps_type", "steps_count", "op", "ok", "stderr", "file", "escape", "extra"]:
        bad = copy.deepcopy(expected)
        observation = bad["observations"][name]
        if mode == "missing":
            del bad["observations"][name]
        elif mode == "foreign":
            bad["observations"]["foreign"] = bad["observations"].pop(name)
        elif mode == "steps_type":
            observation["result"]["steps"] = False
        elif mode == "steps_count":
            observation["result"]["steps"].clear()
        elif mode == "op":
            observation["result"]["steps"][0]["op"] = "foreign"
        elif mode == "ok":
            observation["result"]["steps"][0]["ok"] = 1
        elif mode == "stderr":
            observation["stderr"] = {}
        elif mode == "file":
            observation["files"]["default.log"]["content"] = False
        elif mode == "escape":
            observation["files"]["../outside"] = {"kind": "directory"}
        else:
            observation["result"]["extra"] = True
        invalid_receipts.append(bad)
    for bad in invalid_receipts:
        rejected(lambda: validate_expected(bad, corpus, path))

    invalid_corpora = []
    for mode in ["schema", "commit", "empty", "duplicate", "actions_type", "actions_empty", "actions_bound", "unknown", "op_type", "id_type", "id_empty", "id_bound", "unicode", "env_key", "env_value", "env_nul", "cwd_escape", "cwd_type", "missing_logger", "endpoint_escape", "format_type", "setup_type", "extra"]:
        bad = copy.deepcopy(corpus)
        case = bad["cases"][0]
        actions = case["input"]["actions"]
        if mode == "schema":
            bad["schema"] = "invalid"
        elif mode == "commit":
            bad["runtime_commit"] = "branch"
        elif mode == "empty":
            bad["cases"] = []
        elif mode == "duplicate":
            bad["cases"][1]["name"] = case["name"]
        elif mode == "actions_type":
            case["input"]["actions"] = False
        elif mode == "actions_empty":
            actions.clear()
        elif mode == "actions_bound":
            case["input"]["actions"] = [{"op": "default", "id": "a"}] * 65
        elif mode == "unknown":
            actions[0] = {"op": "unknown"}
        elif mode == "op_type":
            actions[0] = {"op": []}
        elif mode == "id_type":
            actions[0]["id"] = False
        elif mode == "id_empty":
            actions[0]["id"] = ""
        elif mode == "id_bound":
            actions[0]["id"] = "a" * 65
        elif mode == "unicode":
            actions[0]["id"] = "\ud800"
        elif mode == "env_key":
            actions[0] = {"op": "env", "name": "PATH", "value": "value"}
        elif mode == "env_value":
            actions[0] = {"op": "env", "name": "TEAQL_DOMAIN", "value": []}
        elif mode == "env_nul":
            actions[0] = {"op": "env", "name": "TEAQL_DOMAIN", "value": "a\0b"}
        elif mode == "cwd_escape":
            actions[0] = {"op": "cwd", "value": "$ROOT/../outside"}
        elif mode == "cwd_type":
            actions[0] = {"op": "cwd", "value": False}
        elif mode == "missing_logger":
            actions[0] = {"op": "injected", "id": "a", "logger": "missing"}
        elif mode == "endpoint_escape":
            actions[0] = {"op": "scoped", "id": "a", "endpoint": "../outside", "format": "json"}
        elif mode == "format_type":
            actions[0] = {"op": "scoped", "id": "a", "endpoint": "events.log", "format": False}
        elif mode == "setup_type":
            case["setup"] = False
        else:
            case["input"]["unknown"] = True
        invalid_corpora.append(bad)
    flags = ["-O"] if sys.flags.optimize else []
    with tempfile.TemporaryDirectory(prefix="teaql_logger_context_controls_") as directory:
        incoming = Path(directory) / "input.json"
        for bad in invalid_corpora:
            incoming.write_text(json.dumps(bad))
            rejected(lambda: corpus_inputs(incoming))
        receipt = Path(directory) / "expected.json"
        receipt.write_text(json.dumps(invalid_receipts[0]))
        result = subprocess.run([sys.executable, *flags, str(HERE / "compare_runtime_logging_context.py"),
            "--cpp", str(Path(directory) / "never_execute"), "--expected", str(receipt)], capture_output=True, text=True)
        if result.returncode == 0 or "complete exact-source" not in result.stderr:
            raise ContractError("The CLI must reject a corrupt receipt before candidate execution")

    original = {"result": {"steps": [{"op": "default", "ok": True}]},
                "stdout": "", "stderr": TELEMETRY_NOTICE, "files": {}}
    actual = copy.deepcopy(original)
    actual["stderr"] = ""
    if observation_match(actual, original) != TELEMETRY_BOUNDARY:
        raise ContractError("The documented excluded-adapter notice must have its own classification")
    for suffix in ["private failure\n", TELEMETRY_NOTICE]:
        altered = copy.deepcopy(original)
        altered["stderr"] += suffix
        if observation_match(actual, altered) is not None:
            raise ContractError("The scope boundary cannot hide additional or duplicate diagnostics")
    altered = copy.deepcopy(actual)
    altered["result"]["steps"][0]["ok"] = 1
    if observation_match(altered, original) is not None or equivalent(True, 1):
        raise ContractError("The comparison must retain typed action outcomes")
    print(f"Context controls: {len(invalid_receipts)} receipts, {len(invalid_corpora)} corpora, 1 CLI and exact scope-boundary controls")


if __name__ == "__main__":
    main()
