#!/usr/bin/env python3
"""Unconditional input/output admission for public logger reconfiguration."""
import copy
import json
from pathlib import Path
import posixpath
import tempfile

from runtime_logging_contract import COMMIT, HERE, ROOT, ContractError, checked_json, digest, equivalent, observe as base_observe, relative_path, validate_original_test_log
from runtime_logging_boundary_contract import corpus_inputs as base_corpus_inputs

SCHEMA = "teaql.cpp.runtime_logging_reconfiguration_observations.v1"
FIXTURE = HERE / "original_runtime_logging_reconfiguration.rs"


def scalar_text(value):
    if not isinstance(value, str):
        return False
    try:
        value.encode("utf-8")
        return True
    except UnicodeError:
        return False


def validate_path(value):
    if value is None:
        return
    if not scalar_text(value):
        raise ContractError("A native path assignment requires scalar text or null")
    path = value.replace("$ROOT", "/teaql-owned-root")
    if not path.startswith("/"):
        path = "/teaql-owned-root/" + path
    if not posixpath.normpath(path).startswith("/teaql-owned-root/"):
        raise ContractError("Retargeted native paths and lock siblings must stay inside the owned directory")


def corpus_inputs(path):
    document = checked_json(path.read_text())
    if (not isinstance(document, dict) or set(document) != {"schema", "runtime_commit", "cases"}
            or document["schema"] != "teaql.cpp.runtime_logging_reconfiguration_corpus.v1"
            or document["runtime_commit"] != COMMIT or not isinstance(document["cases"], list) or not document["cases"]):
        raise ContractError("An exact-source reconfiguration corpus is required")
    projection = copy.deepcopy(document)
    projection["schema"] = "teaql.cpp.runtime_logging_corpus.v1"
    for case in projection["cases"]:
        if not isinstance(case, dict) or not isinstance(case.get("input"), dict):
            raise ContractError("Every reconfiguration input is an object")
        actions = case["input"].pop("actions", None)
        if not isinstance(actions, list) or not actions or len(actions) > 64:
            raise ContractError("One to 64 bounded public actions are required")
        for action in actions:
            if not isinstance(action, dict) or not isinstance(action.get("op"), str):
                raise ContractError("Every public action is a named object")
            op = action["op"]
            if op in {"name", "format", "path", "size", "files"}:
                if set(action) != {"op", "value"}:
                    raise ContractError("Configuration assignment requires exactly one value")
                value = action["value"]
                if op in {"name", "format"} and not scalar_text(value):
                    raise ContractError("Rust String assignment requires valid scalar text")
                if op == "path":
                    validate_path(value)
                if op in {"size", "files"} and (type(value) is not int or not 0 <= value <= (2**64 - 1 if op == "size" else 2**32 - 1)):
                    raise ContractError("Unsigned assignment exceeds its public field width")
            elif op == "write":
                if (set(action) - {"op", "level", "event", "message", "fields"}
                        or any(not scalar_text(v) for k, v in action.items() if k not in {"op", "fields"})):
                    raise ContractError("Invalid public write action")
            elif op != "snapshot" or set(action) != {"op"}:
                raise ContractError("Unknown public configuration action")
    # Reuse the previously qualified constructor/setup admission without adding
    # an alternate runtime configuration implementation. The projection is
    # task-owned and removed even on invalid input or optimized Python.
    with tempfile.TemporaryDirectory(prefix="teaql_logger_assignment_admission_") as directory:
        projected = Path(directory) / "constructor.json"
        projected.write_text(json.dumps(projection))
        base_corpus_inputs(projected)
    return document


def observe(executable, case, base_environment=None):
    constructor_case = copy.deepcopy(case)
    for action in constructor_case["input"]["actions"]:
        if action["op"] == "path":
            validate_path(action["value"])
    observed = base_observe(executable, constructor_case, base_environment)
    result = observed["result"]
    root = result.pop("root", None)
    if not isinstance(root, str) or not Path(root).is_absolute() or not Path(root).name.startswith("teaql_runtime_logging_case_"):
        raise ContractError("The observer must identify its isolated working directory")
    snapshots = [result["initial"], *[step["snapshot"] for step in result["steps"]]] if result.get("ok") is True else []
    for snapshot in snapshots:
        if snapshot.get("path") is not None:
            if not isinstance(snapshot["path"], str):
                raise ContractError("A public native path snapshot must be text")
            snapshot["path"] = snapshot["path"].replace(root, "$ROOT")
    return observed


def snapshot(value):
    if (not isinstance(value, dict) or set(value) != {"name", "format", "path", "max_size", "max_files"}
            or not scalar_text(value["name"]) or not scalar_text(value["format"])
            or (value["path"] is not None and not scalar_text(value["path"]))
            or type(value["max_size"]) is not int or not 0 <= value["max_size"] <= 2**64 - 1
            or type(value["max_files"]) is not int or not 0 <= value["max_files"] <= 2**32 - 1):
        raise ContractError("Malformed public configuration snapshot")
    validate_path(value["path"])


def validate_expected(expected, corpus, path):
    if (not isinstance(expected, dict) or set(expected) != {"schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "source_sha256", "observations"}
            or expected["schema"] != SCHEMA or expected["runtime_commit"] != COMMIT
            or expected["corpus_sha256"] != digest(path) or expected["fixture_sha256"] != digest(FIXTURE)
            or expected["source_sha256"] != digest(ROOT / ".reference/teaql_rs_8_2_0/teaql-runtime/src/runtime_logging.rs")
            or not isinstance(expected["observations"], dict)
            or set(expected["observations"]) != {case["name"] for case in corpus["cases"]}):
        raise ContractError("A complete exact-source reconfiguration receipt is required")
    for case in corpus["cases"]:
        value = expected["observations"][case["name"]]
        if (not isinstance(value, dict) or set(value) != {"result", "stdout", "stderr", "files"}
                or not isinstance(value["result"], dict) or type(value["result"].get("ok")) is not bool
                or not isinstance(value["stdout"], str) or not isinstance(value["stderr"], str) or not isinstance(value["files"], dict)):
            raise ContractError("Malformed reconfiguration observation")
        result = value["result"]
        if result["ok"]:
            if set(result) != {"ok", "initial", "steps"} or not isinstance(result["steps"], list) or len(result["steps"]) != len(case["input"]["actions"]):
                raise ContractError("Every public action must retain its intermediate snapshot")
            snapshot(result["initial"])
            for step, action in zip(result["steps"], case["input"]["actions"]):
                if (not isinstance(step, dict) or set(step) != {"op", "snapshot"} | ({"written"} if action["op"] == "write" else set())
                        or step["op"] != action["op"] or ("written" in step and type(step["written"]) is not bool)):
                    raise ContractError("Malformed public action outcome")
                snapshot(step["snapshot"])
        elif set(result) != {"ok", "error"} or result["error"] != "Runtime logging initialization failed":
            raise ContractError("Initialization exposes only its fixed error")
        for name, file in value["files"].items():
            relative_path(name)
            if not isinstance(file, dict) or not isinstance(file.get("kind"), str) or file["kind"] not in {"file", "directory", "symlink"}:
                raise ContractError("Invalid destination observation")
            kind = file["kind"]
            if (set(file) != {"kind"} | ({"content"} if kind == "file" else {"target"} if kind == "symlink" else set())
                    or (kind == "file" and not isinstance(file["content"], str))
                    or (kind == "symlink" and not isinstance(file["target"], str))):
                raise ContractError("Invalid destination observation fields")
    return expected
