#!/usr/bin/env python3
"""Reject malformed logger corpora/receipts and unsafe destinations, also under -O."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from runtime_logging_contract import HERE, ContractError, checked_json, corpus_inputs, equivalent, validate_destination, validate_expected, validate_original_test_log


def rejected(callback):
    try:
        callback()
    except ContractError:
        return
    raise ContractError("A corrupt logging contract was accepted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    corpus_path = HERE / "runtime_logging_corpus.json"
    corpus = corpus_inputs(corpus_path)
    expected = checked_json(args.expected.read_text())
    validate_expected(expected, corpus, corpus_path)
    for first, second in [(False, 0), (True, 1), (1, 1.0)]:
        if equivalent({"result": first}, {"result": second}):
            raise ContractError("Boolean/integer/float substitutions cannot pass a differential")
    invalid_expected = []
    for key in ["schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "source_sha256"]:
        bad = copy.deepcopy(expected)
        bad[key] = "corrupt"
        invalid_expected.append(bad)
    for mode in ["missing", "foreign", "extra", "result_bool", "result_size", "result_path", "result_writes", "result_error", "file_kind", "file_path", "file_type"]:
        bad = copy.deepcopy(expected)
        if mode == "missing":
            del bad["observations"]["size/0"]
        elif mode == "foreign":
            bad["observations"]["foreign"] = bad["observations"].pop("size/0")
        elif mode == "extra":
            bad["extra"] = True
        elif mode == "result_bool":
            bad["observations"]["size/0"]["result"]["ok"] = 0
        elif mode == "result_size":
            bad["observations"]["size/2"]["result"]["value"] = True
        elif mode == "result_path":
            bad["observations"]["name/0"]["result"]["path"] = "/outside"
        elif mode == "result_writes":
            bad["observations"]["name/0"]["result"]["writes"] = [True]
        elif mode == "result_error":
            bad["observations"]["name/6"]["result"]["error"] = "unsafe details"
        elif mode == "file_kind":
            bad["observations"]["name/0"]["files"]["events.log"]["kind"] = []
        elif mode == "file_path":
            files = bad["observations"]["name/0"]["files"]
            files["../foreign"] = files.pop("events.log")
        else:
            bad["observations"]["name/0"]["files"]["events.log"]["content"] = False
        invalid_expected.append(bad)
    for bad in invalid_expected:
        rejected(lambda: validate_expected(bad, corpus, corpus_path))
    invalid_corpora = []
    for mode in ["schema", "commit", "empty", "duplicate", "unknown", "mode", "directory", "setup_escape", "setup_kind", "environment", "writes", "write_type", "models", "external_path", "external_uri", "uri_escape", "relative_escape"]:
        bad = copy.deepcopy(corpus)
        data = bad["cases"][0]["input"]
        if mode == "schema":
            bad["schema"] = "corrupt"
        elif mode == "commit":
            bad["runtime_commit"] = "active_branch"
        elif mode == "empty":
            bad["cases"] = []
        elif mode == "duplicate":
            bad["cases"][1]["name"] = bad["cases"][0]["name"]
        elif mode == "unknown":
            data["unknown"] = True
        elif mode == "mode":
            data["mode"] = []
        elif mode == "directory":
            data["working_directory"] = "/outside"
        elif mode == "setup_escape":
            bad["cases"][0]["setup"] = [{"kind": "directory", "path": "../outside"}]
        elif mode == "setup_kind":
            bad["cases"][0]["setup"] = [{"kind": [], "path": "owned"}]
        elif mode == "environment":
            data["environment"] = {"TEAQL_DOMAIN": 42}
        elif mode == "writes":
            data["writes"] = False
        elif mode == "write_type":
            data["writes"] = [{"level": True}]
        elif mode == "models":
            data["model_names"] = [False]
        else:
            data.pop("mode")
            data.pop("value")
            data["environment"] = {"TEAQL_LOG_ENDPOINT": {"external_path": "/outside/log", "external_uri": "file:/outside/log", "uri_escape": "file:$ROOT/%2e%2e/outside", "relative_escape": "../outside"}[mode]}
        invalid_corpora.append(bad)
    flags = ["-O"] if sys.flags.optimize else []
    with tempfile.TemporaryDirectory(prefix="teaql_runtime_logging_controls_") as directory:
        path = Path(directory) / "corpus.json"
        for bad in invalid_corpora:
            path.write_text(json.dumps(bad))
            rejected(lambda: corpus_inputs(path))
        receipt = Path(directory) / "expected.json"
        receipt.write_text(json.dumps(invalid_expected[0]))
        result = subprocess.run([sys.executable, *flags, str(HERE / "compare_runtime_logging.py"), "--cpp", str(Path(directory) / "never_execute"), "--expected", str(receipt)], capture_output=True, text=True)
        if result.returncode == 0 or "complete exact-source corpus" not in result.stderr:
            raise ContractError("The CLI must reject a corrupt receipt before starting a probe")
    valid_log = (args.expected.parent / "original_1.log").read_text()
    validate_original_test_log(valid_log, 0)
    for text, code in [(valid_log, 1), (valid_log.replace("31 passed", "30 passed"), 0),
                       (valid_log.replace("0 ignored", "1 ignored"), 0),
                       (valid_log.replace("... ok", "... ignored", 1), 0),
                       (valid_log.replace("default_startup_and_append_across_two_starts", "configuration_units_and_invalid_values"), 0),
                       (valid_log.replace("runtime_logging::tests::process_helper", "foreign::worker"), 0)]:
        rejected(lambda: validate_original_test_log(text, code))
    print(f"RuntimeLogger controls: {len(invalid_expected)} receipt, {len(invalid_corpora)} corpus, 6 original-log and 1 CLI rejection")


if __name__ == "__main__":
    main()
