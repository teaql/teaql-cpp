#!/usr/bin/env python3
"""Admit bounded constructor sequences and preserve original startup evidence."""
import copy
import json
from pathlib import Path
import posixpath
import tempfile

from runtime_logging_contract import COMMIT, HERE, ROOT, ENVIRONMENT_KEYS, ContractError, checked_json, digest, equivalent, observe, relative_path, validate_original_test_log
from runtime_logging_boundary_contract import corpus_inputs as base_inputs
from runtime_logging_reconfiguration_contract import scalar_text

SCHEMA = "teaql.cpp.runtime_logging_context_observations.v1"
FIXTURE = HERE / "original_runtime_logging_context.rs"


def identity(value):
    if not scalar_text(value) or not value or len(value) > 64:
        raise ContractError("A bounded Context/logger identity is required")


def corpus_inputs(path):
    corpus = checked_json(path.read_text())
    if (not isinstance(corpus, dict) or set(corpus) != {"schema", "runtime_commit", "cases"}
            or corpus["schema"] != "teaql.cpp.runtime_logging_context_corpus.v1" or corpus["runtime_commit"] != COMMIT
            or not isinstance(corpus["cases"], list) or not corpus["cases"]):
        raise ContractError("An exact-source constructor corpus is required")
    projected = {"schema": "teaql.cpp.runtime_logging_corpus.v1", "runtime_commit": COMMIT, "cases": []}
    names = []
    for case in corpus["cases"]:
        if (not isinstance(case, dict) or set(case) != {"name", "input", "setup", "process_environment"}
                or not scalar_text(case["name"]) or not case["name"] or not isinstance(case["input"], dict)
                or set(case["input"]) != {"working_directory", "actions"} or case["input"]["working_directory"] != "$ROOT"
                or not isinstance(case["input"]["actions"], list) or not 1 <= len(case["input"]["actions"]) <= 64
                or not isinstance(case["process_environment"], dict) or set(case["process_environment"]) - ENVIRONMENT_KEYS
                or any(not scalar_text(v) or "\0" in v for v in case["process_environment"].values())):
            raise ContractError("Every constructor case requires an exact owned input")
        names.append(case["name"])
        environment = dict(case["process_environment"])
        logger_ids = set()
        for index, action in enumerate(case["input"]["actions"]):
            if not isinstance(action, dict) or not isinstance(action.get("op"), str):
                raise ContractError("Every constructor action must be named")
            op = action["op"]
            expected_keys = {"default": {"op", "id"}, "close": {"op", "id"},
                "logger": {"op", "id", "endpoint", "format"}, "scoped": {"op", "id", "endpoint", "format"},
                "injected": {"op", "id", "logger"}, "env": {"op", "name", "value"}, "cwd": {"op", "value"}}
            if op not in expected_keys or set(action) != expected_keys[op]:
                raise ContractError("Unknown constructor action or fields")
            if "id" in action:
                identity(action["id"])
            if op == "injected":
                identity(action["logger"])
                if action["logger"] not in logger_ids:
                    raise ContractError("An injected logger must have been declared")
            if op == "env":
                if not isinstance(action["name"], str) or action["name"] not in ENVIRONMENT_KEYS:
                    raise ContractError("Only the five logging environment variables may change")
                value = action["value"]
                if value is not None and (not scalar_text(value) or "\0" in value):
                    raise ContractError("Environment assignments cannot contain NUL or invalid text")
                if value is None:
                    environment.pop(action["name"], None)
                else:
                    environment[action["name"]] = value
            if op == "cwd":
                value = action["value"]
                if not scalar_text(value) or "\0" in value:
                    raise ContractError("A working directory must be scalar native text")
                normalized = posixpath.normpath(value.replace("$ROOT", "/teaql-owned-root"))
                if normalized != "/teaql-owned-root" and not normalized.startswith("/teaql-owned-root/"):
                    raise ContractError("Working directory changes must stay in the owned root")
            configuration = dict(environment)
            if op in {"logger", "scoped"}:
                if not scalar_text(action["endpoint"]) or not scalar_text(action["format"]):
                    raise ContractError("Explicit logger options require scalar text")
                configuration = {"TEAQL_LOG_ENDPOINT": action["endpoint"], "TEAQL_LOG_FORMAT": action["format"]}
                if op == "logger":
                    logger_ids.add(action["id"])
            projected["cases"].append({"name": case["name"] + "/" + str(index),
                "input": {"working_directory": "$ROOT", "environment": configuration},
                "setup": copy.deepcopy(case["setup"]), "process_environment": {}})
    if len(set(names)) != len(names):
        raise ContractError("Constructor case identities must be unique")
    with tempfile.TemporaryDirectory(prefix="teaql_context_logger_admission_") as directory:
        target = Path(directory) / "projected.json"
        target.write_text(json.dumps(projected))
        base_inputs(target)
    return corpus


def validate_expected(expected, corpus, path):
    if (not isinstance(expected, dict) or set(expected) != {"schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "source_sha256", "observations"}
            or expected["schema"] != SCHEMA or expected["runtime_commit"] != COMMIT
            or expected["corpus_sha256"] != digest(path) or expected["fixture_sha256"] != digest(FIXTURE)
            or expected["source_sha256"] != digest(ROOT / ".reference/teaql_rs_8_2_0/teaql-runtime/src/runtime_logging.rs")
            or not isinstance(expected["observations"], dict)
            or set(expected["observations"]) != {case["name"] for case in corpus["cases"]}):
        raise ContractError("A complete exact-source constructor receipt is required")
    for case in corpus["cases"]:
        value = expected["observations"][case["name"]]
        if (not isinstance(value, dict) or set(value) != {"result", "stdout", "stderr", "files"}
                or not isinstance(value["result"], dict) or set(value["result"]) != {"steps"}
                or not isinstance(value["result"]["steps"], list)
                or len(value["result"]["steps"]) != len(case["input"]["actions"])
                or not isinstance(value["stdout"], str) or not isinstance(value["stderr"], str)
                or not isinstance(value["files"], dict)):
            raise ContractError("Malformed constructor observation")
        for step, action in zip(value["result"]["steps"], case["input"]["actions"]):
            if not isinstance(step, dict) or set(step) != {"op", "ok"} or step["op"] != action["op"] or type(step["ok"]) is not bool:
                raise ContractError("Malformed constructor action outcome")
        for name, item in value["files"].items():
            relative_path(name)
            if not isinstance(item, dict) or not isinstance(item.get("kind"), str) or item["kind"] not in {"file", "directory", "symlink"}:
                raise ContractError("Malformed constructor destination")
            kind = item["kind"]
            if (set(item) != {"kind"} | ({"content"} if kind == "file" else {"target"} if kind == "symlink" else set())
                    or (kind == "file" and not isinstance(item["content"], str))
                    or (kind == "symlink" and not isinstance(item["target"], str))):
                raise ContractError("Malformed constructor destination fields")
    return expected
