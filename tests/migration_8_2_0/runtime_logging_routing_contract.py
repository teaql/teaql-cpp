#!/usr/bin/env python3
"""Unconditional admission of bounded public SQL/audit routing observations."""
from runtime_logging_contract import COMMIT, HERE, ROOT, ContractError, checked_json, digest, equivalent, observe, relative_path, validate_original_test_log

SCHEMA = "teaql.cpp.runtime_logging_routing_observations.v1"
FIXTURE = HERE / "original_runtime_logging_routing.rs"
FLAGS = {"logging", "diagnostics", "correlation", "ancestry", "lineage", "failure", "debug", "reject"}


def corpus_inputs(path):
    corpus = checked_json(path.read_text())
    if (not isinstance(corpus, dict) or set(corpus) != {"schema", "runtime_commit", "cases"}
            or corpus["schema"] != "teaql.cpp.runtime_logging_routing_corpus.v1" or corpus["runtime_commit"] != COMMIT
            or not isinstance(corpus["cases"], list) or not 1 <= len(corpus["cases"]) <= 128):
        raise ContractError("An exact-source bounded routing corpus is required")
    names = []
    for case in corpus["cases"]:
        if (not isinstance(case, dict) or set(case) != {"name", "input", "setup", "process_environment"}
                or not isinstance(case["name"], str) or not case["name"] or len(case["name"]) > 100
                or case["setup"] != [] or case["process_environment"] != {} or not isinstance(case["input"], dict)):
            raise ContractError("Every routing case requires a named, owned input")
        data = case["input"]
        if (set(data) != FLAGS | {"working_directory", "mode", "format", "outcome", "operation"}
                or data["working_directory"] != "$ROOT" or any(type(data[key]) is not bool for key in FLAGS)
                or not isinstance(data["mode"], str) or data["mode"] not in {"sql", "audit"}
                or not isinstance(data["format"], str) or data["format"] not in {"json", "human"}
                or not isinstance(data["outcome"], str) or data["outcome"] not in {"success", "failure", "cancelled", "unknown"}
                or type(data["operation"]) is not int or not 0 <= data["operation"] <= 6):
            raise ContractError("Only the complete typed routing input is admitted")
        names.append(case["name"])
    if len(names) != len(set(names)):
        raise ContractError("Routing case identities must be unique")
    return corpus


def validate_trace(value):
    if not isinstance(value, list):
        raise ContractError("A complete typed trace is required")
    for node in value:
        if (not isinstance(node, dict) or set(node) != {"kind", "name", "detail"}
                or any(not isinstance(item, str) for item in node.values())):
            raise ContractError("Malformed routing trace node")


def validate_expected(expected, corpus, path):
    if (not isinstance(expected, dict) or set(expected) != {"schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "source_sha256", "observations"}
            or expected["schema"] != SCHEMA or expected["runtime_commit"] != COMMIT
            or expected["corpus_sha256"] != digest(path) or expected["fixture_sha256"] != digest(FIXTURE)
            or expected["source_sha256"] != digest(ROOT / ".reference/teaql_rs_8_2_0/teaql-runtime/src/runtime_logging.rs")
            or not isinstance(expected["observations"], dict) or set(expected["observations"]) != {case["name"] for case in corpus["cases"]}):
        raise ContractError("A complete exact-source routing receipt is required")
    for case in corpus["cases"]:
        value = expected["observations"][case["name"]]
        if (not isinstance(value, dict) or set(value) != {"result", "stdout", "stderr", "files"}
                or not isinstance(value["stdout"], str) or not isinstance(value["stderr"], str)
                or not isinstance(value["files"], dict) or not isinstance(value["result"], dict)):
            raise ContractError("Malformed routing observation")
        result = value["result"]
        if (set(result) != {"ok", "log_count", "unified", "diagnostics", "custom"}
                or type(result["ok"]) is not bool or type(result["log_count"]) is not int
                or not 0 <= result["log_count"] <= 1 or not isinstance(result["unified"], list)
                or not isinstance(result["diagnostics"], list) or len(result["diagnostics"]) > 1
                or not isinstance(result["custom"], list) or len(result["custom"]) > 4):
            raise ContractError("Malformed typed routing result")
        for item in result["unified"]:
            validate_trace(item)
        for event in result["diagnostics"]:
            if (not isinstance(event, dict) or set(event) != {"trace_id", "span_id", "attributes"}
                    or not isinstance(event["trace_id"], str) or not isinstance(event["span_id"], str)
                    or not isinstance(event["attributes"], dict)):
                raise ContractError("Malformed diagnostic identity")
            attributes = event["attributes"]
            required = {"teaql.sql.debug", "teaql.sql.log_mode", "teaql.sql.operation", "teaql.sql.outcome", "teaql.sql.elapsed_us", "teaql.intent.comment", "teaql.intent.purpose", "teaql.trace_chain", "teaql.trace_path", "teaql.mutation_lineage", "teaql.sql.result_count"}
            if (set(attributes) != required
                    or type(attributes["teaql.sql.elapsed_us"]) is not int
                    or type(attributes["teaql.sql.result_count"]) is not int
                    or any(not isinstance(item, str) for key, item in attributes.items() if key not in {"teaql.sql.elapsed_us", "teaql.sql.result_count"})):
                raise ContractError("Malformed complete diagnostic attributes")
            for name in ["teaql.trace_chain", "teaql.trace_path", "teaql.mutation_lineage"]:
                validate_trace(checked_json(attributes[name]))
        for item in result["custom"]:
            if (not isinstance(item, dict) or set(item) != {"field", "value", "masked", "truncated"}
                    or not isinstance(item["field"], str) or (item["value"] is not None and not isinstance(item["value"], str))
                    or type(item["masked"]) is not bool or type(item["truncated"]) is not bool):
                raise ContractError("Malformed custom audit projection")
        for name, item in value["files"].items():
            relative_path(name)
            if (not isinstance(item, dict) or not isinstance(item.get("kind"), str) or item["kind"] not in {"file", "directory"}
                    or set(item) != ({"kind", "content"} if item.get("kind") == "file" else {"kind"})
                    or (item.get("kind") == "file" and not isinstance(item["content"], str))):
                raise ContractError("Malformed owned routing output")
    return expected
