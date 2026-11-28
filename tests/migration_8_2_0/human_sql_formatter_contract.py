"""Canonical public human SQL formatting inputs and exact-source observations."""
import copy
import hashlib
import itertools
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

from stream_capture_decision_contract import ContractError, same, strict_json

ROOT = Path(__file__).resolve().parents[2]
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
CORPUS = ROOT / "tests/parity/human_sql_formatter_corpus_8_2_0.json"
FIXTURE = ROOT / "tests/parity/human_sql_formatter_8_2_0_original.rs"
SCHEMA = "teaql.cpp.human_sql_formatter_observations.v1"
SOURCES = ["teaql-runtime/src/log_formatter.rs", "teaql-runtime/src/context/logging.rs",
           "teaql-data-service/src/sql_log.rs", "teaql-core/src/trace.rs",
           "teaql-core/src/request_tree.rs"]
KINDS = ["Operation", "Request", "Relation", "Entity", "Provider", "Sql",
         "Comment", "Purpose", "AuditReason"]


def require(condition, message):
    if not condition:
        raise ContractError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def reference_hashes():
    reference = ROOT / ".reference/teaql_rs_8_2_0"
    return {name: digest(reference/name) for name in SOURCES}


def canonical_cases():
    def trace(kind, name, detail, identity=None):
        return {"kind": kind, "entity": name, "detail": detail, "id": identity}

    traces = [[], [trace("Request", "Order", "review order", "7")],
              [trace(kind, "Order_"+str(index), "step "+str(index), None if index % 2 else "9")
               for index, kind in enumerate(KINDS)]]
    trees = [None, [],
             [{"id": "0", "parent": None, "kind": "Purpose", "name": "Order",
               "detail": "review", "method": None}],
             [{"id": "0", "parent": None, "kind": "Purpose", "name": "Order",
               "detail": "root intent", "method": None},
              {"id": "1", "parent": "0", "kind": "Comment", "name": "Order.items",
               "detail": "load details", "method": "execute_for_list"},
              {"id": "2", "parent": "1", "kind": "Sql", "name": "Order.items.count",
               "detail": "nested aggregate", "method": ""}]]
    base = {"caller_trace": [], "business_trace": [], "request_tree": None,
            "outcome": None, "comment": "review order", "purpose": "business date 2020-01-02",
            "audit_reason": None, "safe_sql": "MASKED; NOT REPLAYABLE SELECT ?",
            "summary": "1 rows", "elapsed": ["0", "1500"], "operation": "Select"}
    cases = []

    def add(name, **changes):
        value = copy.deepcopy(base)
        value.update(copy.deepcopy(changes))
        cases.append({"name": name, "input": value})

    for caller, business, tree, outcome, safe in itertools.product(
            range(3), range(3), range(4), [None, "success", "failure", "cancelled"], [False, True]):
        add(f"caller_{caller}_business_{business}_tree_{tree}_{outcome}_safe_{int(safe)}",
            caller_trace=traces[caller], business_trace=traces[business], request_tree=trees[tree],
            outcome=outcome, safe_sql=base["safe_sql"] if safe else "")
    for index, duration in enumerate([(0, 0), (0, 499), (0, 500), (0, 1499), (0, 1500),
                                      (0, 999999999), (1, 999999999), (2**64-1, 999999999)]):
        add("duration_"+str(index), elapsed=[str(value) for value in duration])
    for operation in ["Select", "Insert", "Update", "Delete", "Recover"]:
        add("operation_"+operation, operation=operation)
    for index, values in enumerate([(None, None, None), ("", "", ""),
                                   ('quote " and slash \\', "line\nnext\tcell", "audit\0reason")]):
        add("optional_intent_"+str(index), comment=values[0], purpose=values[1], audit_reason=values[2],
            caller_trace=traces[2], business_trace=traces[1], request_tree=trees[3])
    for kind in KINDS:
        add("kind_"+kind, caller_trace=[trace(kind, "Caller", "physical scope", "18446744073709551615")],
            business_trace=[trace(kind, "Business", "business scope", "0")])
    unicode_text = '🔐 e\u0301 中文 \u0085\u2028\u2029\0\t\r\n\b\f"\\\x7f'
    add("unicode_and_control", comment=unicode_text, purpose="[2001-02-03 04:05:06.789]",
        audit_reason=unicode_text, summary=unicode_text, safe_sql="SELECT 'safe 🔐'",
        caller_trace=[trace("Sql", unicode_text, "[2002-03-04 05:06:07.890]\n"+unicode_text)],
        business_trace=[trace("Request", unicode_text, unicode_text)],
        request_tree=[{"id": "0", "parent": None, "kind": "Purpose", "name": unicode_text,
                       "detail": unicode_text, "method": None}])
    add("long_trace_and_text", comment="review "*1000,
        caller_trace=[trace("Sql", "Caller", "path "+str(index)) for index in range(64)],
        business_trace=[trace("Request", "Order", "business "+str(index)) for index in range(64)],
        request_tree=trees[3])
    return cases


def validate_corpus(value):
    expected = {"schema": "teaql.cpp.human_sql_formatter_corpus.v1", "runtime_commit": COMMIT,
                "cases": canonical_cases()}
    require(same(value, expected), "The complete canonical human SQL corpus is required")
    return value["cases"]


def validate_observations(value, cases):
    require(type(value) is list and len(value) == len(cases), "Every formatter case needs one observation")
    for case, item in zip(cases, value):
        require(type(item) is dict and set(item) == {"name", "text", "source_intact"}
                and item["name"] == case["name"] and type(item["text"]) is str
                and item["text"].startswith("[<timestamp>]-[") and item["source_intact"] is True,
                "Malformed formatter output or mutated input")
        require(all(marker not in item["text"] for marker in
                    ["RAW_SQL_MUST_NOT_RENDER", "PATH_MUST_NOT_RENDER", "CONTEXT_TRACE_MUST_NOT_RENDER"]),
                "The formatter used an unrelated or unsafe source")
    return value


def validate_expected(value, cases):
    require(type(value) is dict and set(value) == {"schema", "runtime_commit", "corpus_sha256",
            "fixture_sha256", "source_sha256", "observations"}, "Malformed original formatter record")
    require(value["schema"] == SCHEMA and value["runtime_commit"] == COMMIT
            and value["corpus_sha256"] == digest(CORPUS) and value["fixture_sha256"] == digest(FIXTURE)
            and same(value["source_sha256"], reference_hashes()), "The original formatter source binding differs")
    return validate_observations(value["observations"], cases)


def observe(executable, cases, environment=None):
    require(same(cases, canonical_cases()), "Only the complete canonical formatter corpus may execute")
    executable = Path(executable).resolve()
    require(executable.is_file(), "The formatter executable must finish linking before execution")
    env = {key: value for key, value in (os.environ if environment is None else environment).items()
           if not key.startswith("TEAQL_")}
    env.update(TEAQL_LOG_ENDPOINT="off", TEAQL_TELEMETRY_ENABLED="false")
    with tempfile.TemporaryDirectory(prefix="teaql_human_sql_formatter_case_") as directory:
        owned = Path(directory)
        step = subprocess.run([str(executable)], cwd=owned, env=env, capture_output=True, text=True,
            input="".join(json.dumps(case, ensure_ascii=False)+"\n" for case in cases), timeout=90)
        require(step.returncode == 0 and not step.stderr and step.stdout.endswith("\n"),
                "Formatter observer failed: "+step.stderr[-1200:])
        lines = step.stdout.split("\n")[:-1]
        require(len(lines) == len(cases), "The formatter observer changed the physical LF protocol")
        values = []
        for line in lines:
            value = strict_json(line)
            require(type(value) is dict and type(value.get("text")) is str,
                    "A formatter observation needs its actual text")
            text, replaced = re.subn(r"^\[[0-9]{4}-[0-9]{2}-[0-9]{2} [0-9]{2}:[0-9]{2}:[0-9]{2}\.[0-9]{3}\]",
                                    "[<timestamp>]", value["text"], count=1)
            require(replaced == 1, "Only the original leading UTC timestamp may be normalized")
            value["text"] = text
            values.append(value)
        validate_observations(values, cases)
        require(not any(owned.iterdir()), "Direct formatting must not create output files")
    require(not owned.exists(), "The owned formatter execution directory must be removed")
    return values
