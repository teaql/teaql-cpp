"""Exact-source standalone logging inputs, isolated execution and receipts."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

from stream_capture_decision_contract import ContractError, same, strict_json
from runtime_logging_contract import normalize_content, physical_lines

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
CORPUS = HERE / "standalone_logging_corpus.json"
FIXTURE = HERE / "original_standalone_logging.rs"
SCHEMA = "teaql.cpp.standalone_logging_observations.v1"
SOURCES = ["teaql-runtime/src/log_formatter.rs", "teaql-runtime/src/log_privacy.rs",
           "teaql-runtime/src/runtime_logging.rs", "teaql-runtime/src/event.rs"]
ENVIRONMENT_KEYS = {
    "TEAQL_DOMAIN", "TEAQL_LOG_ENDPOINT", "TEAQL_LOG_MAX_SIZE",
    "TEAQL_LOG_MAX_FILES", "TEAQL_LOG_FORMAT", "TEAQL_AUDIT_LOG",
    "TEAQL_SQL_LOG", "TEAQL_TOOL_LOG", "TEAQL_AUDIT_LOG_ENTITIES",
    "TEAQL_SQL_LOG_TABLES", "TEAQL_TOOL_LOG_FOCUS", "TEAQL_TRACE_MODE",
    "TEAQL_TRACE_OFF_ACK", "TEAQL_SQL_DEBUG_ENDPOINT", "TEAQL_AUDIT_DEBUG_ENDPOINT",
    "TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS",
}
ACK = "I_UNDERSTAND_SENSITIVE_DATA_MAY_BE_WRITTEN_TO_DISK"
TRACE_ACK = "__i_agree_to_disable_runtime_trace_only_for_extreme_performance_testing"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def canonical_cases():
    cases = []

    def add(name, steps=None, **environment):
        env = {"TEAQL_LOG_ENDPOINT": "runtime.log", "TEAQL_LOG_FORMAT": "json"}
        env.update(environment)
        env = {key: value for key, value in env.items() if value is not None}
        cases.append({"name": name, "input": {"env": env, "steps": steps or [{"op": "sql"}, {"op": "audit"}]}})

    for endpoint in ["runtime.log", "nested/runtime.log", "stdout", "stderr", "-", "off"]:
        for fmt in ["json", "human"]:
            add("destination_"+str(len(cases)), TEAQL_LOG_ENDPOINT=endpoint, TEAQL_LOG_FORMAT=fmt)
    add("default_destination", TEAQL_LOG_ENDPOINT=None)
    add("domain_destination", TEAQL_LOG_ENDPOINT=None, TEAQL_DOMAIN="school")
    add("invalid_format", TEAQL_LOG_FORMAT="debug", steps=[{"op": "sql"}])
    add("invalid_format_filtered_sql", TEAQL_LOG_FORMAT="debug", TEAQL_SQL_LOG="_silent", steps=[{"op": "sql"}])
    add("invalid_format_filtered_audit", TEAQL_LOG_FORMAT="debug", TEAQL_AUDIT_LOG="_silent", steps=[{"op": "audit"}])
    add("off_does_not_initialize", TEAQL_LOG_ENDPOINT="off", TEAQL_LOG_FORMAT="debug")
    for mode in ["_silent", "_summary", "_full", "_full_with_payload", "unknown"]:
        add("sql_level_"+str(len(cases)), TEAQL_SQL_LOG=mode)
        add("audit_level_"+str(len(cases)), TEAQL_AUDIT_LOG=mode)
    for tables in ["ORDERS", "no_match", "", " orders , missing "]:
        add("sql_filter_"+str(len(cases)), TEAQL_SQL_LOG_TABLES=tables)
    for entities in ["ORDER", "no_match", "", " Order , Missing "]:
        add("audit_filter_"+str(len(cases)), TEAQL_AUDIT_LOG_ENTITIES=entities)
    for outcome in [None, "success", "failure", "cancelled"]:
        add("sql_outcome_"+str(len(cases)), steps=[{"op": "sql", "outcome": outcome}])
    add("invalid_sql_is_omitted", steps=[{"op": "sql", "invalid": True}])
    add("ordinary_ignores_plaintext_ack", TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS=ACK)
    for endpoint, level, ack in [("runtime.log", "_full_with_payload", ACK),
                                 ("off", "_full_with_payload", ACK),
                                 ("runtime.log", "_full", ACK),
                                 ("runtime.log", "_full_with_payload", "incorrect"),
                                 ("off", "_silent", ACK)]:
        add("audit_debug_"+str(len(cases)), steps=[{"op": "audit"}], TEAQL_LOG_ENDPOINT=endpoint,
            TEAQL_AUDIT_LOG=level, TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS=ack,
            TEAQL_AUDIT_DEBUG_ENDPOINT="sensitive.log")
    add("audit_debug_human_off", steps=[{"op": "audit"}], TEAQL_LOG_ENDPOINT="off",
        TEAQL_LOG_FORMAT="human", TEAQL_AUDIT_LOG="_full_with_payload",
        TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS=ACK, TEAQL_AUDIT_DEBUG_ENDPOINT="sensitive.log")
    add("blank_audit_debug", steps=[{"op": "audit"}], TEAQL_AUDIT_LOG="_full_with_payload",
        TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS=ACK, TEAQL_AUDIT_DEBUG_ENDPOINT=" \t ")
    add("audit_debug_entity_filter", steps=[{"op": "audit"}], TEAQL_AUDIT_LOG="_full_with_payload",
        TEAQL_AUDIT_LOG_ENTITIES="Missing", TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS=ACK,
        TEAQL_AUDIT_DEBUG_ENDPOINT="sensitive.log")
    add("cached_silent_config", TEAQL_SQL_LOG="_silent", steps=[{"op": "config"},
        {"op": "sql", "env": {"TEAQL_SQL_LOG": "_full"}}, {"op": "audit"}])
    add("cached_enabled_config", steps=[{"op": "config"},
        {"op": "sql", "env": {"TEAQL_SQL_LOG": "_silent"}}, {"op": "audit"}])
    add("cached_off_gate", TEAQL_LOG_ENDPOINT="off", steps=[{"op": "sql"},
        {"op": "sql", "env": {"TEAQL_LOG_ENDPOINT": "other.log"}}, {"op": "audit"}])
    add("default_key_retarget_and_reuse", steps=[{"op": "sql"},
        {"op": "audit", "env": {"TEAQL_LOG_ENDPOINT": "other.log"}},
        {"op": "sql", "env": {"TEAQL_LOG_ENDPOINT": "runtime.log"}}, {"op": "audit"}])
    add("default_key_format_changes", steps=[{"op": "sql"},
        {"op": "audit", "env": {"TEAQL_LOG_FORMAT": "human"}},
        {"op": "sql", "env": {"TEAQL_LOG_FORMAT": "json"}}])
    add("startup_once_for_mixed_calls", steps=[{"op": op} for op in ["sql", "audit", "sql", "audit"]])
    add("file_failure_is_fail_open", steps=[{"op": "sql"}, {"op": "block", "path": "runtime.log"},
                                           {"op": "audit"}, {"op": "sql"}])
    add("trace_off_acknowledged", TEAQL_TRACE_MODE="off", TEAQL_TRACE_OFF_ACK=TRACE_ACK)
    add("trace_off_unacknowledged", TEAQL_TRACE_MODE="off", TEAQL_TRACE_OFF_ACK="incorrect")
    add("sensitive_and_ordinary_destinations", TEAQL_AUDIT_LOG="_full_with_payload",
        TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS=ACK, TEAQL_AUDIT_DEBUG_ENDPOINT="sensitive.log")
    return cases


def validate_corpus(value):
    expected = {"schema": "teaql.cpp.standalone_logging_corpus.v1", "runtime_commit": COMMIT,
                "cases": canonical_cases()}
    if not same(value, expected):
        raise ContractError("The complete canonical standalone logging corpus is required")
    return value["cases"]


def normalize(value):
    # Only the formatter-owned prefix on a physical line is time-dependent.
    # Business timestamps, field values and all output destinations stay visible.
    output = []
    for line in physical_lines(normalize_content(value)):
        line = re.sub(r"^\[\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3}\]",
                      "[<timestamp>]", line)
        output.append(line)
    return "".join(output)


def observe(executable, case, base_environment=None):
    if not any(same(case, original) for original in canonical_cases()):
        raise ContractError("Only a canonical owned standalone case can execute")
    executable = executable.resolve()
    if not executable.is_file():
        raise ContractError("A completed standalone probe executable is required")
    with tempfile.TemporaryDirectory(prefix="teaql_standalone_logging_case_") as directory:
        owned = Path(directory)
        environment = dict(os.environ if base_environment is None else base_environment)
        for key in ENVIRONMENT_KEYS:
            environment.pop(key, None)
        completed = subprocess.run([str(executable)], input=json.dumps(case["input"]),
            text=True, capture_output=True, env=environment, cwd=owned, timeout=45)
        lines = physical_lines(completed.stdout)
        results = [line for line in lines if line.startswith("TEAQL_PROBE_RESULT ")]
        if completed.returncode != 0 or len(results) != 1 or not results[0].endswith("\n"):
            raise ContractError("Standalone probe protocol failed: "+case["name"]+" "+completed.stderr[-1200:])
        result = strict_json(results[0].removeprefix("TEAQL_PROBE_RESULT "))
        files = {}
        for path in sorted(owned.rglob("*")):
            if path.is_symlink():
                raise ContractError("Standalone logging must not create symlinks")
            relative = str(path.relative_to(owned))
            if path.is_dir():
                files[relative] = {"kind": "directory"}
            elif path.is_file():
                files[relative] = {"kind": "file", "content": normalize(path.read_bytes().decode("utf-8"))}
            else:
                raise ContractError("Unexpected standalone destination object")
        observation = {"result": result, "stdout": normalize("".join(line for line in lines if line not in results)),
                       "stderr": normalize(completed.stderr), "files": files}
        validate_observation(observation, case)
        return observation


def validate_observation(value, case):
    if (not isinstance(value, dict) or set(value) != {"result", "stdout", "stderr", "files"}
            or not isinstance(value["stdout"], str) or not isinstance(value["stderr"], str)
            or not isinstance(value["files"], dict) or not isinstance(value["result"], dict)
            or set(value["result"]) != {"steps", "source_intact"}
            or value["result"]["source_intact"] is not True
            or not isinstance(value["result"]["steps"], list)
            or len(value["result"]["steps"]) != len(case["input"]["steps"])):
        raise ContractError("Malformed standalone logging observation")
    for expected, step in zip(case["input"]["steps"], value["result"]["steps"]):
        if (not isinstance(step, dict) or set(step) != {"op", "ok"}
                or step["op"] != expected["op"] or type(step["ok"]) is not bool):
            raise ContractError("Every standalone operation needs its exact result")
    for name, entry in value["files"].items():
        if (not isinstance(name, str) or not name or "\x00" in name
                or Path(name).is_absolute() or ".." in Path(name).parts
                or not isinstance(entry, dict) or entry.get("kind") not in {"file", "directory"}
                or set(entry) != ({"kind", "content"} if entry["kind"] == "file" else {"kind"})
                or (entry["kind"] == "file" and not isinstance(entry["content"], str))):
            raise ContractError("Malformed owned standalone output")


def reference_hashes(reference):
    return {name: digest(reference / name) for name in SOURCES}


def validate_expected(value, cases):
    keys = {"schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "source_sha256", "observations"}
    if (not isinstance(value, dict) or set(value) != keys or value["schema"] != SCHEMA
            or value["runtime_commit"] != COMMIT or not same(cases, canonical_cases())
            or value["corpus_sha256"] != digest(CORPUS) or value["fixture_sha256"] != digest(FIXTURE)
            or value["source_sha256"] != reference_hashes(ROOT/".reference/teaql_rs_8_2_0")
            or not isinstance(value["observations"], dict)
            or set(value["observations"]) != {case["name"] for case in cases}):
        raise ContractError("The exact complete standalone reference receipt is required")
    for case in cases:
        validate_observation(value["observations"][case["name"]], case)
    return value


def validate_tests_log(raw):
    names = re.findall(r"^test log_formatter::diagnostic_log_tests::([a-z0-9_]+) \.\.\. ok$", raw, re.M)
    expected = {"bounded_diagnostic_log_marks_partial_sql_non_executable",
                "ordinary_audit_formatters_disclose_field_names_but_not_values",
                "bounded_sensitive_audit_log_does_not_split_utf8",
                "raw_audit_output_requires_full_with_payload_level"}
    summaries = re.findall(r"^test result: ok\. ([0-9]+) passed; 0 failed; 0 ignored; 0 measured;", raw, re.M)
    if len(names) != 4 or set(names) != expected or summaries != ["4"]:
        raise ContractError("The four unchanged original formatter/privacy tests must pass")
    return sorted(names)
