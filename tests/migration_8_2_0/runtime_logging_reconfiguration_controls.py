#!/usr/bin/env python3
"""Reject malformed assignment sequences and false original receipts under -O too."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from runtime_logging_reconfiguration_contract import HERE, ContractError, checked_json, corpus_inputs, equivalent, validate_expected


def rejected(callback):
    try:
        callback()
    except ContractError:
        return
    raise ContractError("An invalid reconfiguration contract was admitted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    path = HERE / "runtime_logging_reconfiguration_corpus.json"
    corpus = corpus_inputs(path)
    expected = checked_json(args.expected.read_text())
    validate_expected(expected, corpus, path)
    name = corpus["cases"][0]["name"]
    invalid_receipts = []
    for field in ["schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "source_sha256"]:
        bad = copy.deepcopy(expected)
        bad[field] = "corrupt"
        invalid_receipts.append(bad)
    for mode in ["missing", "foreign", "bool", "size", "files", "format", "path", "steps", "op", "written", "file"]:
        bad = copy.deepcopy(expected)
        result = bad["observations"][name]["result"]
        if mode == "missing":
            del bad["observations"][name]
        elif mode == "foreign":
            bad["observations"]["foreign"] = bad["observations"].pop(name)
        elif mode == "bool":
            result["ok"] = 1
        elif mode == "size":
            result["initial"]["max_size"] = True
        elif mode == "files":
            result["initial"]["max_files"] = 2**32
        elif mode == "format":
            result["initial"]["format"] = {}
        elif mode == "path":
            result["initial"]["path"] = "/outside"
        elif mode == "steps":
            result["steps"].pop()
        elif mode == "op":
            result["steps"][0]["op"] = "foreign"
        elif mode == "written":
            next(step for step in result["steps"] if step["op"] == "write")["written"] = 0
        else:
            bad["observations"][name]["files"]["events.log"]["content"] = False
        invalid_receipts.append(bad)
    for bad in invalid_receipts:
        rejected(lambda: validate_expected(bad, corpus, path))
    invalid_corpora = []
    for mode in ["schema", "commit", "empty", "duplicate", "actions_type", "actions_empty", "actions_bound", "unknown", "op_type", "name_type", "unicode", "size_bool", "size_negative", "size_overflow", "files_float", "files_overflow", "path_type", "path_root", "path_escape", "write_type", "extra"]:
        bad = copy.deepcopy(corpus)
        actions = bad["cases"][0]["input"]["actions"]
        if mode == "schema":
            bad["schema"] = "invalid"
        elif mode == "commit":
            bad["runtime_commit"] = "branch"
        elif mode == "empty":
            bad["cases"] = []
        elif mode == "duplicate":
            bad["cases"][1]["name"] = bad["cases"][0]["name"]
        elif mode == "actions_type":
            bad["cases"][0]["input"]["actions"] = False
        elif mode == "actions_empty":
            actions.clear()
        elif mode == "actions_bound":
            bad["cases"][0]["input"]["actions"] = [{"op": "snapshot"}] * 65
        elif mode == "unknown":
            actions[0] = {"op": "unknown"}
        elif mode == "op_type":
            actions[0] = {"op": []}
        elif mode == "name_type":
            actions[0] = {"op": "name", "value": False}
        elif mode == "unicode":
            actions[0] = {"op": "format", "value": "\ud800"}
        elif mode == "size_bool":
            actions[0] = {"op": "size", "value": True}
        elif mode == "size_negative":
            actions[0] = {"op": "size", "value": -1}
        elif mode == "size_overflow":
            actions[0] = {"op": "size", "value": 2**64}
        elif mode == "files_float":
            actions[0] = {"op": "files", "value": 1.0}
        elif mode == "files_overflow":
            actions[0] = {"op": "files", "value": 2**32}
        elif mode == "path_type":
            actions[0] = {"op": "path", "value": {}}
        elif mode == "path_root":
            actions[0] = {"op": "path", "value": "$ROOT"}
        elif mode == "path_escape":
            actions[0] = {"op": "path", "value": "../outside"}
        elif mode == "write_type":
            actions[0] = {"op": "write", "level": True}
        else:
            bad["cases"][0]["input"]["unknown"] = True
        invalid_corpora.append(bad)
    flags = ["-O"] if sys.flags.optimize else []
    with tempfile.TemporaryDirectory(prefix="teaql_logger_reconfiguration_controls_") as directory:
        incoming = Path(directory) / "input.json"
        for bad in invalid_corpora:
            incoming.write_text(json.dumps(bad))
            rejected(lambda: corpus_inputs(incoming))
        receipt = Path(directory) / "expected.json"
        receipt.write_text(json.dumps(invalid_receipts[0]))
        command = [sys.executable, *flags, str(HERE / "compare_runtime_logging_reconfiguration.py"),
                   "--cpp", str(Path(directory) / "never_execute"), "--expected", str(receipt)]
        result = subprocess.run(command, text=True, capture_output=True)
        if result.returncode == 0 or "complete exact-source" not in result.stderr:
            raise ContractError("CLI receipt corruption must fail before running the candidate")
    if equivalent({"written": False}, {"written": 0}) or equivalent({"size": 1}, {"size": 1.0}):
        raise ContractError("Boolean/integer/float substitutions cannot pass the comparison")
    print(f"Reconfiguration controls: {len(invalid_receipts)} receipts, {len(invalid_corpora)} corpora, 1 CLI and 2 typed comparisons")


if __name__ == "__main__":
    main()
