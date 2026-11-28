"""Strict shared inputs and source-bound SQL privacy/export observations."""
import hashlib
import itertools
import json
import math
import os
from pathlib import Path
import subprocess
import tempfile

from stream_capture_decision_contract import ContractError, NOTICE, digest, same, strict_json

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
CORPUS = HERE / "sql_diagnostic_privacy_corpus.json"
FIXTURE = HERE / "original_sql_diagnostic_privacy.rs"
SCHEMA = "teaql.cpp.sql_diagnostic_privacy_observations.v1"
SOURCES = ["teaql-runtime/src/context/logging.rs", "teaql-runtime/src/telemetry_sql.rs",
           "teaql-runtime/src/log_privacy.rs", "teaql-runtime/src/telemetry.rs",
           "teaql-core/src/request_tree.rs", "teaql-core/src/value.rs", "teaql-sql/src/types.rs",
           "teaql-runtime/src/log_formatter.rs"]
WARNING = ("TeaQL WARNING: sensitive plaintext logging enabled; application data may be written "
           "to disk. Authentication secrets remain redacted.\n")
SCENARIOS = ["baseline", "unknown_policy", "short_policy", "long_policy", "short_mask",
             "raw_safe", "raw_literal", "previous_omission", "missing_bind", "unused_bind",
             "unknown_dialect", "unicode", "nested_credential", "reverse_time", "huge_time",
             "result_max", "affected_max", "failure", "cancelled", "batch_children",
             "no_metadata", "debug_opt_in", "capability_fault", "sink_fault"]


def canonical_cases():
    return [{"name": f"{scenario}_l{int(logging)}_d{int(diagnostics)}_c{int(correlation)}",
             "input": {"scenario": scenario, "logging": logging,
                       "diagnostics": diagnostics, "correlation": correlation}}
            for scenario, logging, diagnostics, correlation in itertools.product(
                SCENARIOS, [False, True], [False, True], [False, True])]


def validate_corpus(value):
    if not same(value, {"schema": "teaql.cpp.sql_diagnostic_privacy_corpus.v1", "cases": canonical_cases()}):
        raise ContractError("The complete canonical 192-case SQL privacy corpus is required")
    return value["cases"]


def validate_trace(value):
    if type(value) is not list or len(value) > 16:
        raise ContractError("A bounded trace array is required")
    kinds = {"operation", "request", "relation", "entity", "provider", "sql", "comment", "purpose", "audit_reason"}
    for node in value:
        if (type(node) is not dict or set(node) != {"kind", "name", "detail"}
                or any(type(item) is not str for item in node.values()) or node["kind"] not in kinds):
            raise ContractError("Malformed diagnostic trace node")


def validate_tree(value):
    if value is None:
        return
    if type(value) is not list or len(value) > 8:
        raise ContractError("A bounded request-tree array is required")
    for node in value:
        required = {"id", "parentId", "kind", "name", "detail"}
        if (type(node) is not dict or set(node) not in [required, required | {"method"}]
                or type(node["id"]) is not int or not 0 <= node["id"] <= 16
                or (node["parentId"] is not None
                    and (type(node["parentId"]) is not int or not 0 <= node["parentId"] <= 16))
                or type(node["kind"]) is not str or node["kind"] not in ["purpose", "comment"]
                or any(type(node[key]) is not str for key in ["name", "detail"])
                or ("method" in node and type(node["method"]) is not str)):
            raise ContractError("Malformed typed request-tree node")


def validate_entry(value):
    texts = {"sql", "debug", "pretty", "summary"}
    optional_texts = {"comment", "purpose", "audit_reason", "mode", "omission"}
    required = texts | optional_texts | {"params", "trace", "path", "tree", "lineage", "masks",
                                         "result_count", "affected_rows", "elapsed_us"}
    if (type(value) is not dict or set(value) != required
            or any(type(value[key]) is not str for key in texts)
            or any(value[key] is not None and type(value[key]) is not str for key in optional_texts)
            or type(value["params"]) is not list or len(value["params"]) > 3
            or type(value["masks"]) is not list or len(value["masks"]) > 3
            or any(type(item) is not bool for item in value["masks"])
            or type(value["elapsed_us"]) is not int or not 0 <= value["elapsed_us"] <= 2**63-1):
        raise ContractError("Malformed retained SQL entry")
    for parameter in value["params"]:
        validate_json_value(parameter)
    for key in ["result_count", "affected_rows"]:
        if value[key] is not None and (type(value[key]) is not int or not 0 <= value[key] <= 2**64-1):
            raise ContractError("Malformed unsigned execution count")
    validate_trace(value["trace"])
    validate_trace(value["path"])
    validate_tree(value["tree"])
    if value["lineage"] is not None:
        validate_trace(value["lineage"])


def validate_json_value(value, depth=0):
    if depth > 16:
        raise ContractError("Nested parameter evidence exceeds the fixture limit")
    if value is None or type(value) in [str, bool, int]:
        return
    if type(value) is float and math.isfinite(value):
        return
    if type(value) is list:
        for item in value:
            validate_json_value(item, depth+1)
        return
    if type(value) is dict and all(type(key) is str for key in value):
        for item in value.values():
            validate_json_value(item, depth+1)
        return
    raise ContractError("Malformed or non-finite parameter evidence")


def validate_event(value):
    if (type(value) is not dict or set(value) != {"trace_id", "span_id", "attributes"}
            or type(value["trace_id"]) is not str or type(value["span_id"]) is not str
            or type(value["attributes"]) is not dict):
        raise ContractError("Malformed diagnostic event")
    attributes = value["attributes"]
    strings = {"teaql.sql.debug", "teaql.sql.log_mode", "teaql.sql.operation", "teaql.sql.outcome",
               "teaql.intent.comment", "teaql.intent.purpose", "teaql.trace_chain", "teaql.trace_path",
               "teaql.mutation_lineage"}
    optional = {"teaql.request_tree", "teaql.sql.result_count", "teaql.sql.affected_rows"}
    if (not strings | {"teaql.sql.elapsed_us"} <= set(attributes)
            or not set(attributes) <= strings | optional | {"teaql.sql.elapsed_us"}
            or any(type(attributes[key]) is not str for key in strings)
            or type(attributes["teaql.sql.elapsed_us"]) is not int
            or not 0 <= attributes["teaql.sql.elapsed_us"] <= 2**63-1):
        raise ContractError("Malformed complete diagnostic attributes")
    for key in ["teaql.sql.result_count", "teaql.sql.affected_rows"]:
        if key in attributes and (type(attributes[key]) is not int or not -2**63 <= attributes[key] <= 2**63-1):
            raise ContractError("Malformed signed telemetry count")
    for key in ["teaql.trace_chain", "teaql.trace_path", "teaql.mutation_lineage"]:
        validate_trace(strict_json(attributes[key]))
    if "teaql.request_tree" in attributes:
        if type(attributes["teaql.request_tree"]) is not str:
            raise ContractError("Request tree diagnostic must be serialized JSON")
        validate_tree(strict_json(attributes["teaql.request_tree"]))


def validate_result(value, case):
    if (type(value) is not dict or set(value) != {"ok", "source_unchanged", "logs", "unified", "diagnostics", "sensitive_warning"}
            or type(value["ok"]) is not bool or type(value["source_unchanged"]) is not bool
            or type(value["sensitive_warning"]) is not bool
            or any(type(value[key]) is not list or len(value[key]) > 2
                   for key in ["logs", "unified", "diagnostics"])):
        raise ContractError("Malformed typed SQL privacy observation")
    for entry in value["logs"] + value["unified"]:
        validate_entry(entry)
    for event in value["diagnostics"]:
        validate_event(event)
    return value


def parse_result(returncode, stdout, stderr):
    if (type(returncode) is not int or returncode != 0 or type(stdout) is not str
            or type(stderr) is not str or stderr not in ["", NOTICE, WARNING, NOTICE+WARNING, WARNING+NOTICE]):
        raise ContractError("Probe failed or emitted unexpected diagnostics")
    lines = stdout.splitlines()
    if len(lines) != 1 or not lines[0].startswith("TEAQL_PROBE_RESULT "):
        raise ContractError("Exactly one complete protocol result is required")
    result = strict_json(lines[0][len("TEAQL_PROBE_RESULT "):])
    if type(result) is not dict or "sensitive_warning" in result:
        raise ContractError("Diagnostic-warning evidence must come from the actual protocol")
    result["sensitive_warning"] = WARNING in stderr
    return result


def observe(executable, case, environment=None):
    env = dict(os.environ if environment is None else environment)
    env.update({"TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"})
    with tempfile.TemporaryDirectory(prefix="teaql_sql_privacy_case_") as owned:
        result = subprocess.run([str(Path(executable).resolve())], input=json.dumps(case["input"])+"\n",
                                cwd=owned, env=env, text=True, capture_output=True, timeout=15)
    try:
        value = validate_result(parse_result(result.returncode, result.stdout, result.stderr), case)
    except (ValueError, TypeError, KeyError) as error:
        raise ContractError(f"Rejected {case['name']}: exit={result.returncode}, stderr={result.stderr!r}") from error
    return value, {"stdout_sha256": hashlib.sha256(result.stdout.encode()).hexdigest(),
                   "stderr_sha256": hashlib.sha256(result.stderr.encode()).hexdigest(),
                   "standard_telemetry_notice": NOTICE in result.stderr}


def reference_hashes():
    return {name: digest(ROOT / ".reference/teaql_rs_8_2_0" / name) for name in SOURCES}


def validate_expected(value, cases):
    if not same(cases, canonical_cases()):
        raise ContractError("Receipt validation requires the complete canonical case list")
    keys = {"schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "source_sha256", "observations"}
    if (type(value) is not dict or set(value) != keys or value["schema"] != SCHEMA
            or value["runtime_commit"] != COMMIT or value["corpus_sha256"] != digest(CORPUS)
            or value["fixture_sha256"] != digest(FIXTURE)
            or not same(value["source_sha256"], reference_hashes())
            or type(value["observations"]) is not dict
            or set(value["observations"]) != {case["name"] for case in cases}):
        raise ContractError("A complete exact-source SQL privacy receipt is required")
    for case in cases:
        validate_result(value["observations"][case["name"]], case)
    return value["observations"]
