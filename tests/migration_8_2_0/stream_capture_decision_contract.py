"""Strict shared-input and receipt validation for the stream capture boundary."""
import hashlib
import itertools
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
CORPUS = HERE / "stream_capture_decision_corpus.json"
FIXTURE = HERE / "original_stream_capture_decision.rs"
SCHEMA = "teaql.cpp.stream_capture_observations.v1"
SOURCES = ["teaql-runtime/src/data_service/resolved.rs", "teaql-runtime/src/data_service/types.rs",
           "teaql-runtime/src/telemetry_sql.rs", "teaql-data-service/src/lib.rs",
           "teaql-data-service/src/dynamic_fields.rs", "teaql-runtime/src/dynamic_fields.rs"]
NOTICE = ("TeaQL telemetry: supported, disabled. Enable full masked diagnostics with "
          "TEAQL_TELEMETRY_ENABLED=true TEAQL_TELEMETRY_SERVICE_NAME=<application-name> "
          "TEAQL_TELEMETRY_OTLP_ENDPOINT=<collector-url>\n")


class ContractError(ValueError):
    pass


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def strict_json(text):
    def pairs(items):
        result = {}
        for key, value in items:
            if key in result:
                raise ContractError("Duplicate JSON key")
            result[key] = value
        return result

    def invalid_constant(value):
        raise ContractError("Non-finite JSON constant: " + value)

    try:
        return json.loads(text, object_pairs_hook=pairs, parse_constant=invalid_constant)
    except (TypeError, json.JSONDecodeError) as error:
        raise ContractError("Malformed JSON") from error


def same(left, right):
    if type(left) is not type(right):
        return False
    if isinstance(left, dict):
        return set(left) == set(right) and all(same(left[key], right[key]) for key in left)
    if isinstance(left, list):
        return len(left) == len(right) and all(same(a, b) for a, b in zip(left, right))
    return left == right


def canonical_cases():
    result = []
    for select, dynamic, bits, consume in itertools.product(
            [False, True], [False, True], itertools.product([False, True], repeat=4),
            ["unpolled", "one", "end", "pending"]):
        name = f"s{int(select)}_d{int(dynamic)}_bits" + "".join(str(int(b)) for b in bits) + "_" + consume
        result.append({"name": name, "input": {"select": select, "dynamic": dynamic,
                                             "diagnostics": list(bits), "consume": consume}})
    return result


def validate_corpus(value):
    expected = {"schema": "teaql.cpp.stream_capture_corpus.v1", "cases": canonical_cases()}
    if not same(value, expected):
        raise ContractError("The complete canonical 256-case corpus is required")
    return value["cases"]


def validate_result(value, case):
    flags = {"request_capture", "request_debug", "observer", "dynamic", "pending"}
    counts = {"sdk_reads", "intent_classifications", "opens", "closes", "chunks", "rows"}
    if (type(value) is not dict or set(value) != flags | counts
            or any(type(value[key]) is not bool for key in flags)
            or any(type(value[key]) is not int or not 0 <= value[key] <= 16 for key in counts)):
        raise ContractError("Malformed typed stream observation")
    mode = case["input"]["consume"]
    delivered = int(mode in ["one", "end"])
    if (value["opens"] != 1 or value["closes"] != 1
            or value["dynamic"] != case["input"]["dynamic"]
            or value["pending"] != (mode == "pending")
            or value["chunks"] != delivered or value["rows"] != delivered):
        raise ContractError("Incomplete provider/stream lifecycle observation")
    return value


def parse_result(returncode, stdout, stderr):
    if (type(returncode) is not int or returncode != 0 or type(stdout) is not str
            or type(stderr) is not str or stderr not in ["", NOTICE]):
        raise ContractError("Probe failed or emitted unexpected diagnostics")
    lines = stdout.splitlines()
    if len(lines) != 1 or not lines[0].startswith("TEAQL_PROBE_RESULT "):
        raise ContractError("Exactly one complete protocol result is required")
    return strict_json(lines[0][len("TEAQL_PROBE_RESULT "):])


def observe(executable, case, environment=None):
    env = dict(os.environ if environment is None else environment)
    env.update({"TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"})
    with tempfile.TemporaryDirectory(prefix="teaql_stream_capture_case_") as owned:
        result = subprocess.run([str(Path(executable).resolve())],
                                input=json.dumps(case["input"]) + "\n", cwd=owned, env=env,
                                text=True, capture_output=True, timeout=15)
    value = validate_result(parse_result(result.returncode, result.stdout, result.stderr), case)
    return value, {"stdout_sha256": hashlib.sha256(result.stdout.encode()).hexdigest(),
                   "stderr_sha256": hashlib.sha256(result.stderr.encode()).hexdigest(),
                   "standard_telemetry_notice": result.stderr == NOTICE}


def reference_hashes():
    return {name: digest(ROOT / ".reference/teaql_rs_8_2_0" / name) for name in SOURCES}


def validate_expected(value, cases):
    keys = {"schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "source_sha256", "observations"}
    if (type(value) is not dict or set(value) != keys or value["schema"] != SCHEMA
            or value["runtime_commit"] != COMMIT or value["corpus_sha256"] != digest(CORPUS)
            or value["fixture_sha256"] != digest(FIXTURE)
            or not same(value["source_sha256"], reference_hashes())
            or type(value["observations"]) is not dict
            or set(value["observations"]) != {case["name"] for case in cases}):
        raise ContractError("A complete exact-source stream observation receipt is required")
    for case in cases:
        validate_result(value["observations"][case["name"]], case)
    return value["observations"]
