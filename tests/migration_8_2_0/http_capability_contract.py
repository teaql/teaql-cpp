"""Canonical public HTTP protocol inputs and exact-source observation receipts."""
import copy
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
CORPUS = HERE / "http_capability_corpus.json"
FIXTURE = HERE / "original_http_capability.rs"
SCHEMA = "teaql.cpp.http_capability_observations.v1"
SOURCES = ["teaql-runtime/src/http.rs", "teaql-runtime/src/context.rs",
           "teaql-core/src/request_tree.rs", "teaql-core/src/trace.rs"]
FAILURES = ["HTTP invalid input", "HTTP profile not configured", "HTTP timeout", "HTTP cancelled",
            "HTTP rate limited", "HTTP circuit open", "HTTP response too large", "HTTP malformed response",
            "HTTP ambiguous outcome", "HTTP upstream failure"]


def canonical_cases():
    cases = []
    base = {"kind": "call", "factory": "new", "profile": "orders", "method": 0,
        "path": "orders/1?token=PRIVATE", "headers": [["X-Request", "PRIVATE-HEADER"]],
        "body": [], "content_type": None, "comment": "load order", "intent_kind": 0,
        "intent": "render order", "retry": 0, "parent": None}

    def add(name, **changes):
        item = copy.deepcopy(base)
        item.update(changes)
        cases.append({"name": name, "input": item})

    for method, intent, retry in itertools.product(range(4), range(2), range(2)):
        add(f"call_m{method}_i{intent}_r{retry}", method=method, intent_kind=intent, retry=retry,
            body=[0, 255] if method in [1, 2] else [])
    for index, profile in enumerate(["", "a", "a"*64, "a"*65, "1orders", "_orders", "a-b_c9", "a/b", "\u79d8"]):
        add("profile_"+str(index), profile=profile)
    for field, content in itertools.product(["path", "comment", "intent"], ["", " ", "\u0085", "\u2003", "x\x00y", "x\u2028y"]):
        add("nonblank_"+field+"_"+str(len(cases)), **{field: content})
    for index, name in enumerate(["Host", "hOsT", "Connection", "Content-Length", "TRANSFER-ENCODING", "", "X space", "X:bad", "X\u0080", "X!#$%&'*+-.^_`|~"]):
        add("header_name_"+str(index), headers=[[name, "value"]])
    for index, value in enumerate(["\r", "\n", "\x00", "\u0085", "\u009f", "\u2028", "\t", ""]):
        add("header_value_"+str(index), headers=[["X-Data", value]])
    for index, value in enumerate(["", "text/x", "x\n", "x\u0080", "\u2028"]):
        add("content_type_"+str(index), content_type=value)
    add("get_body_rejected", body=[1])
    add("delete_body_rejected", method=3, body=[1])
    add("get_factory", factory="get")
    for index, value in enumerate(["PRIVATE-BODY", "\u79d8\u5bc6", ""]):
        add("post_text_"+str(index), factory="post_text", method=1, body=list(value.encode()))
    node = {"kind": 7, "name": "Order", "id": None, "comment": "render graph"}
    comment = {"kind": 6, "name": "Order", "id": None, "comment": "load graph"}
    for index, parent in enumerate([[], [node], [dict(node, kind=8), comment], [comment],
        [dict(node, kind=5)], [dict(node, id=0)], [dict(node, comment="\u2003")],
        [node, node], [node]+[comment]*62, [node]+[comment]*63,
        [dict(node, comment="render\n\u0085\u2028graph"), comment]]):
        add("parent_"+str(index), parent=parent)
    for status, attempts in itertools.product([0, 99, 100, 200, 599, 600, 65535], [0, 1, 255]):
        cases.append({"name":f"response_s{status}_a{attempts}", "input": {
            "kind":"response", "status":status, "attempts":attempts, "body":list(b'PRIVATE-RESPONSE')}})
    bodies = [b'', b'{"ok":true}', b'null', b'[1,2]', b'{"a":1,"a":2}', b'NaN', b'1e400',
              b'\xff', b'\xc0\x80', b'\xed\xa0\x80', b'\xef\xbb\xbfnull', b'"\\u0000"',
              b'\x00', b'"\\ud800"', b'"\\ud83d\\udd11"', b'1.25', b'-0.0',
              b'['*127+b'0'+b']'*127, b'['*128+b'0'+b']'*128]
    for index, body in enumerate(bodies):
        cases.append({"name":"response_body_"+str(index),"input":{
            "kind":"response","status":200,"attempts":1,"body":list(body)}})
    for code in [*range(32), 127, 128, 159, 160, 0x2028, 0x1f511]:
        cases.append({"name":"control_"+str(code),"input":{"kind":"control","text":chr(code)}})
    for mode in ["missing", "ready", "pre_cancelled", "drop_unpolled", "pending_drop",
                 "pending_cancel", "shared_pending_cancel", "cancel_in_provider", "cancelled_waiter"]:
        cases.append({"name":"execute_"+mode,"input":{"kind":"execute","mode":mode,"failure":9}})
    for failure in range(10):
        cases.append({"name":"execute_error_"+str(failure),"input":{"kind":"execute","mode":"error","failure":failure}})
    return cases


def validate_corpus(value):
    if not same(value, {"schema":"teaql.cpp.http_capability_corpus.v1","cases":canonical_cases()}):
        raise ContractError("The complete canonical HTTP corpus is required")
    return value["cases"]


def json_value(value, depth=0):
    if depth > 256:
        raise ContractError("Protocol nesting exceeds the fixture limit")
    if value is None or type(value) in [str, int, bool]:
        return
    if type(value) is float and math.isfinite(value):
        return
    if type(value) is list:
        for item in value: json_value(item, depth+1)
        return
    if type(value) is dict and all(type(key) is str for key in value):
        for item in value.values(): json_value(item, depth+1)
        return
    raise ContractError("Non-JSON or nonfinite protocol value")


def validate_result(value, case):
    json_value(value)
    kind = case["input"]["kind"]
    if type(value) is not dict:
        raise ContractError("A complete typed HTTP observation is required")
    if kind == "control":
        if set(value)!={"control"} or type(value["control"]) is not bool:
            raise ContractError("Malformed Unicode-control observation")
    elif kind == "execute":
        if (set(value)!={"lookup","outcomes","calls","polls","closed","context_ok","token_cancelled"}
                or any(type(value[key]) is not bool for key in ["lookup","context_ok","token_cancelled"])
                or any(type(value[key]) is not int or not 0<=value[key]<=8 for key in ["calls","polls","closed"])
                or type(value["outcomes"]) is not list or len(value["outcomes"])>4
                or any(type(item) is not str or item not in ["ok","pending","dropped",*FAILURES] for item in value["outcomes"])):
            raise ContractError("Malformed cancellable HTTP execution observation")
    elif kind == "call":
        if (set(value)!={"ok","error","debug","data","trace","projection"} or type(value["ok"]) is not bool
                or (value["error"] is not None and value["error"] not in FAILURES)):
            raise ContractError("Malformed HTTP call observation")
        if value["ok"]:
            data=value["data"]
            if (value["error"] is not None or type(value["debug"]) is not str or type(value["projection"]) is not str
                    or type(value["trace"]) is not list or type(data) is not dict
                    or set(data)!={"profile","method","path","headers","body","content_type","comment","intent_kind","intent","retry"}
                    or any(type(data[key]) is not str for key in ["profile","path","comment","intent"])
                    or any(type(data[key]) is not int or not 0<=data[key]<=maximum for key,maximum in [("method",3),("intent_kind",1),("retry",1)])
                    or (data["content_type"] is not None and type(data["content_type"]) is not str)
                    or type(data["headers"]) is not list or type(data["body"]) is not list
                    or any(type(byte) is not int or not 0<=byte<=255 for byte in data["body"])):
                raise ContractError("Incomplete typed HTTP call contents")
            for pair in data["headers"]:
                if type(pair) is not list or len(pair)!=2 or any(type(item) is not str for item in pair):
                    raise ContractError("Malformed HTTP header contents")
            for node in value["trace"]:
                if (type(node) is not dict or set(node)!={"kind","name","id","comment"}
                        or type(node["kind"]) is not int or not 0<=node["kind"]<=8
                        or any(type(node[key]) is not str for key in ["name","comment"])
                        or (node["id"] is not None and (type(node["id"]) is not int or not 0<=node["id"]<=2**64-1))):
                    raise ContractError("Malformed HTTP business lineage")
            projected=strict_json(value["projection"])
            if type(projected) is not list or any(type(node) is not dict or set(node)!={"kind","comment"}
                or type(node["kind"]) is not str or node["kind"] not in ["PURPOSE","AUDIT_REASON","COMMENT"]
                or type(node["comment"]) is not str for node in projected):
                raise ContractError("Malformed safe HTTP projection")
        elif any(value[key] is not None for key in ["debug","data","trace","projection"]) or value["error"] is None:
            raise ContractError("Rejected HTTP call must contain only its value-free failure")
    elif kind == "response":
        required={"ok","error","debug","status","attempts","body","text_ok","text","json_ok","json"}
        if set(value)!=required or type(value["ok"]) is not bool:
            raise ContractError("Malformed HTTP response observation")
        if value["ok"]:
            if (value["error"] is not None or type(value["debug"]) is not str
                    or type(value["status"]) is not int or not 100<=value["status"]<=599
                    or type(value["attempts"]) is not int or not 1<=value["attempts"]<=255
                    or type(value["body"]) is not list
                    or any(type(byte) is not int or not 0<=byte<=255 for byte in value["body"])
                    or any(type(value[key]) is not bool for key in ["text_ok","json_ok"])
                    or (value["text_ok"] and type(value["text"]) is not str)
                    or (not value["text_ok"] and value["text"] is not None)
                    or (not value["json_ok"] and value["json"] is not None)):
                raise ContractError("Incomplete typed HTTP response contents")
        elif value["error"] not in FAILURES or any(value[key] is not None for key in required-{"ok","error"}):
            raise ContractError("Rejected HTTP response must contain only its value-free failure")
    else:
        raise ContractError("Unknown HTTP observation kind")
    return value


def parse_result(returncode, stdout, stderr):
    if type(returncode) is not int or returncode!=0 or type(stdout) is not str or type(stderr) is not str or stderr not in ["",NOTICE]:
        raise ContractError("HTTP probe failed or emitted unexpected diagnostics")
    if not stdout.endswith("\n") or stdout.count("\n")!=1 or not stdout.startswith("TEAQL_PROBE_RESULT "):
        raise ContractError("Exactly one complete HTTP protocol result is required")
    return strict_json(stdout[len("TEAQL_PROBE_RESULT "):-1])


def observe(executable, case, environment=None):
    env=dict(os.environ if environment is None else environment)
    env.update({"TEAQL_LOG_ENDPOINT":"off","TEAQL_TELEMETRY_ENABLED":"false"})
    with tempfile.TemporaryDirectory(prefix="teaql_http_case_") as owned:
        result=subprocess.run([str(Path(executable).resolve())],input=json.dumps(case["input"])+"\n",
            cwd=owned,env=env,text=True,capture_output=True,timeout=15)
    try:
        value=validate_result(parse_result(result.returncode,result.stdout,result.stderr),case)
    except (ValueError,TypeError,KeyError) as error:
        raise ContractError(f"Rejected {case['name']}: exit={result.returncode}, stderr={result.stderr!r}") from error
    return value,{"stdout_sha256":hashlib.sha256(result.stdout.encode()).hexdigest(),
        "stderr_sha256":hashlib.sha256(result.stderr.encode()).hexdigest(),"standard_telemetry_notice":result.stderr==NOTICE}


def reference_hashes():
    return {name:digest(ROOT/".reference/teaql_rs_8_2_0"/name) for name in SOURCES}


def validate_expected(value,cases):
    if not same(cases,canonical_cases()):
        raise ContractError("Complete canonical HTTP cases are required after import too")
    required={"schema","runtime_commit","corpus_sha256","fixture_sha256","source_sha256","observations"}
    if (type(value) is not dict or set(value)!=required or value["schema"]!=SCHEMA or value["runtime_commit"]!=COMMIT
            or value["corpus_sha256"]!=digest(CORPUS) or value["fixture_sha256"]!=digest(FIXTURE)
            or not same(value["source_sha256"],reference_hashes()) or type(value["observations"]) is not dict
            or set(value["observations"])!={case["name"] for case in cases}):
        raise ContractError("A complete exact-source HTTP receipt is required")
    for case in cases:validate_result(value["observations"][case["name"]],case)
    return value["observations"]
