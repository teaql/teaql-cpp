"""Strict canonical inputs and exact-source transaction stream observations."""
import itertools
import os
from pathlib import Path
import subprocess
import tempfile

from stream_capture_decision_contract import ContractError, digest, same, strict_json

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
CORPUS = HERE / "transaction_stream_observation_corpus.json"
FIXTURE = HERE / "original_transaction_stream_observation.rs"
SCHEMA = "teaql.cpp.transaction_stream_observations.v1"
SOURCES = ["teaql-sql/src/executor.rs", "teaql-sql/src/diagnostic_stream.rs",
           "teaql-data-service/src/lib.rs", "teaql-data-service/src/statement_telemetry.rs"]


def canonical_cases():
    result = []
    for capture, observed, factory, rows, chunk, consume, outcome in itertools.product(
            [False, True], [False, True], [False, True], [0, 5], [0, 2],
            ["unpolled", "once", "end"], ["success", "error", "pending"]):
        name = (f"c{int(capture)}_o{int(observed)}_f{int(factory)}_r{rows}_k{chunk}_"
                + consume + "_" + outcome)
        result.append({"name": name, "input": {"capture": capture, "observed": observed,
            "factory": factory, "rows": rows, "chunk": chunk, "consume": consume,
            "outcome": outcome, "fault": "none", "known": True}})
    for fault, consume in itertools.product(["start", "finish", "sink"],
                                           ["unpolled", "once", "end"]):
        result.append({"name": "fault_" + fault + "_" + consume, "input": {
            "capture": True, "observed": True, "factory": True, "rows": 5, "chunk": 2,
            "consume": consume, "outcome": "success", "fault": fault, "known": True}})
    for consume in ["unpolled", "once", "end"]:
        result.append({"name": "unknown_" + consume, "input": {
            "capture": True, "observed": True, "factory": True, "rows": 5, "chunk": 2,
            "consume": consume, "outcome": "success", "fault": "none", "known": False}})
    return result


def validate_corpus(value):
    expected = {"schema": "teaql.cpp.transaction_stream_corpus.v1", "cases": canonical_cases()}
    if not same(value, expected):
        raise ContractError("The complete canonical 300-case transaction corpus is required")
    return value["cases"]


def validate_result(value, case):
    flags = {"native_closed", "release_before_finish", "release_before_sink", "active_after",
             "original_error", "compile_error", "pending"}
    counts = {"provider_calls", "native_polls", "scope_starts", "scope_drops", "errors"}
    arrays = {"native_active", "scope_finishes", "observations", "chunks", "values"}
    if (type(value) is not dict or set(value) != flags | counts | arrays
            or any(type(value[key]) is not bool for key in flags)
            or any(type(value[key]) is not int or not 0 <= value[key] <= 16 for key in counts)
            or any(type(value[key]) is not list or len(value[key]) > 16 for key in arrays)):
        raise ContractError("Malformed typed transaction stream observation")
    if (any(type(item) is not bool for item in value["native_active"])
            or len(value["native_active"]) != value["native_polls"]
            or any(type(item) is not str or item not in ["success", "failure", "cancelled"]
                   for item in value["scope_finishes"])
            or any(type(item) is not int or not 1 <= item <= 5 for item in value["chunks"])
            or any(type(item) is not int or not 1 <= item <= 5 for item in value["values"])
            or len(value["values"]) != sum(value["chunks"])):
        raise ContractError("Malformed poll, delivery or physical-scope observation")
    for observation in value["observations"]:
        if (type(observation) is not dict or set(observation) != {"count", "outcome", "correlated"}
                or type(observation["correlated"]) is not bool
                or (observation["count"] is not None
                    and (type(observation["count"]) is not int or not 0 <= observation["count"] <= 5))
                or (observation["outcome"] is not None
                    and (type(observation["outcome"]) is not str
                         or observation["outcome"] not in ["success", "failure", "cancelled"]))):
            raise ContractError("Malformed observer count, outcome or correlation")
    return value


def parse_result(returncode, stdout, stderr):
    if (type(returncode) is not int or returncode != 0 or type(stdout) is not str
            or type(stderr) is not str or stderr != ""):
        raise ContractError("Probe failed or emitted unexpected diagnostics")
    lines = stdout.splitlines()
    if len(lines) != 1 or not lines[0].startswith("TEAQL_PROBE_RESULT "):
        raise ContractError("Exactly one complete protocol result is required")
    return strict_json(lines[0][len("TEAQL_PROBE_RESULT "):])


def observe(executable, case, environment=None):
    import hashlib
    import json
    env = dict(os.environ if environment is None else environment)
    env.update({"TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"})
    with tempfile.TemporaryDirectory(prefix="teaql_transaction_stream_case_") as owned:
        result = subprocess.run([str(Path(executable).resolve())],
                                input=json.dumps(case["input"]) + "\n", cwd=owned, env=env,
                                text=True, capture_output=True, timeout=15)
    value = validate_result(parse_result(result.returncode, result.stdout, result.stderr), case)
    return value, {"stdout_sha256": hashlib.sha256(result.stdout.encode()).hexdigest(),
                   "stderr_sha256": hashlib.sha256(result.stderr.encode()).hexdigest()}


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
        raise ContractError("A complete exact-source transaction stream receipt is required")
    for case in cases:
        validate_result(value["observations"][case["name"]], case)
    return value["observations"]
