"""Canonical Core/storage inputs and exact-source public observation receipts."""
import copy
import hashlib
import itertools
import json
import os
import re
from pathlib import Path
import subprocess
import tempfile

from stream_capture_decision_contract import ContractError, NOTICE, digest, same, strict_json
from http_capability_contract import json_value

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
CORPUS = HERE / "object_storage_corpus.json"
FIXTURE = HERE / "original_object_storage.rs"
SCHEMA = "teaql.cpp.object_storage_observations.v1"
SOURCES = ["teaql-core/src/object_storage.rs", "teaql-runtime/src/object_storage.rs",
           "teaql-runtime/src/object_storage/tests.rs", "teaql-runtime/src/context.rs"]
CODES = ["InvalidInput", "NotConfigured", "NotFound", "AccessDenied", "Conflict",
         "Timeout", "Unavailable", "Unsupported", "TooLarge", "Io"]


def validate_tests_log(raw):
    if type(raw) is not str or raw.count(NOTICE)>1:
        raise ContractError("Malformed original storage unit-test output")
    normalized=raw.replace(NOTICE, "")
    names=re.findall(r"^test object_storage::tests::([a-z_]+) \.\.\. ok$",normalized,re.M)
    required={"object_storage_validation_and_private_debug", "context_and_error_semantics",
              "bounded_read_and_stream_completion_are_observed_without_keys"}
    summaries=re.findall(r"^test result: ok\. ([0-9]+) passed; 0 failed; 0 ignored; 0 measured;",normalized,re.M)
    if len(names)!=3 or set(names)!=required or sorted(summaries)!=["1","2"]:
        raise ContractError("Exactly the three unchanged Core/runtime storage tests are required")
    return sorted(names)


def canonical_cases():
    cases = []

    def add(name, **value):
        cases.append({"name": name, "input": value})

    keys = ["", " ", "PRIVATE-KEY", "x"*1024, "x"*1025,
            "\u79d8"*341, "\u79d8"*342, "/a/../b?x=y", "\u2028", "\u200b"]
    keys += ["a"+chr(i)+"z" for i in [0, 1, 9, 10, 31, 32, 126, 127, 128, 133, 159, 160]]
    for i, value in enumerate(keys):
        add("key_"+str(i), kind="key", value=value)
    for size, mode in itertools.product([0, 1, 2**32, 5*1024**3, 5*1024**3+1, 2**64-1], [0, 1]):
        add(f"put_size_{size}_{mode}", kind="put", size=size, mode=mode, content_type=None, metadata=None)
    headers = ["", " ", "text/plain", "PRIVATE-CONTENT", "x\ty", "x\ry", "x\ny", "x\x00y", "\u00a0", "\u79d8", "~", "\x7f"]
    for i, value in enumerate(headers):
        add("put_header_"+str(i), kind="put", size=3, mode=1, content_type=value, metadata=None)
    metadata = [[], [["a", "value"]], [["a-", " "]], [["1-a", "~"]], [["", "x"]],
                [["-a", "x"]], [["A", "x"]], [["a_b", "x"]], [["a.b", "x"]],
                [["\u79d8", "x"]], [["x", ""]], [["x", "\u00a0"]], [["x", "\x7f"]],
                [["x", "a\nb"]], [["z", "PRIVATE"], ["a", "first"]]]
    for i, value in enumerate(metadata):
        add("put_metadata_"+str(i), kind="put", size=0, mode=0, content_type=None, metadata=value)
    for seconds, nanos in [(0,0), (0,1), (1,0), (300,0), (604800,0), (604801,0), (1,1), (2**64-1,0)]:
        add(f"read_lifetime_{seconds}_{nanos}", kind="read", seconds=seconds, nanos=nanos,
            default=False, disposition=None, filename=None)
    for mode, name in itertools.product([0,1], [None, "", "PRIVATE.txt", "a b", "~", "a/b", "a\\b", 'a"b', "a\tb", "\u79d8", "\u0085"]):
        add("read_disposition_"+str(len(cases)), kind="read", seconds=300, nanos=0,
            default=True, disposition=mode, filename=name)
    add("read_default", kind="read", seconds=0, nanos=0, default=True, disposition=None, filename=None)
    for url in ["", "opaque", "https://example.invalid/?secret=PRIVATE", "line\nbreak", "\u79d8"]:
        add("url_"+str(len(cases)), kind="url", value=url)
    for i in range(10):
        add("error_"+str(i), kind="error", code=i)
    add("metadata_masked", kind="metadata")

    base = {"kind":"runtime", "action":"get_bytes", "configured":True,
            "comment":"read attachment", "trace":"trace-a", "error":None,
            "metadata_size":3, "chunks":[{"bytes":[97,98,99]}], "present":False,
            "pending_provider":False, "pending_stream":False, "mode":"complete",
            "maximum":10, "put_size":3}

    def runtime(name, **changes):
        value = copy.deepcopy(base)
        value.update(changes)
        add(name, **value)

    for configured, comment in itertools.product([False,True], ["", " ", "\u0085", "\u2003", "read object"]):
        runtime("lookup_"+str(len(cases)), action="lookup", configured=configured, comment=comment)
    for action in ["put", "put_bytes", "get", "get_bytes", "head", "exists", "delete", "read_url"]:
        runtime("success_"+action, action=action)
        runtime("unpolled_"+action, action=action, mode="unpolled")
        runtime("pending_drop_"+action, action=action, mode="provider_drop", pending_provider=True)
    for action in ["get", "get_bytes", "head", "exists", "delete", "read_url", "put", "put_bytes"]:
        for code in [2,3,5,6,7,9]:
            runtime(f"provider_error_{action}_{code}", action=action, error=code)
    for size in [0,2,3,4,2**32,2**64-1]:
        for action in ["get", "get_bytes"]:
            runtime(f"size_{action}_{size}", action=action, metadata_size=size)
    for maximum in [0,2,3,4]:
        runtime("bounded_"+str(maximum), maximum=maximum)
    for mode in ["content_drop", "partial_drop"]:
        runtime(mode, action="get", mode=mode)
    for action in ["get", "get_bytes", "put"]:
        runtime("pending_stream_"+action, action=action, pending_stream=True)
    runtime("pending_stream_drop", action="get", mode="partial_drop", pending_stream=True)
    for chunks in [[], [{"bytes":[]}], [{"bytes":[97]}, {"bytes":[]}, {"bytes":[98,99]}],
                   [{"bytes":[97]}, {"error":3}], [{"error":9}], [{"bytes":[0,255,128]}]]:
        for action in ["get", "get_bytes", "put"]:
            runtime("chunks_"+str(len(cases)), action=action, chunks=chunks)
    for present in [True,False]:
        runtime("head_present_"+str(present), action="head", present=present)
        runtime("exists_present_"+str(present), action="exists", present=present)
    runtime("safe_event_controls", comment="read\nattachment\u0085now", trace="trace\tline\u009fend")
    runtime("safe_event_unicode_separator", comment="read\u2028attachment", trace="trace\u2003a")
    return cases


def validate_corpus(value):
    if not same(value,{"schema":"teaql.cpp.object_storage_corpus.v1","cases":canonical_cases()}):
        raise ContractError("The complete canonical object-storage corpus is required")
    return value["cases"]


def validate_result(value, case):
    json_value(value)
    kind = case["input"]["kind"]
    required = {"ok","error","debug","value"} | ({"state"} if kind=="runtime" else set())
    if (type(value) is not dict or set(value)!=required or type(value["ok"]) is not bool
            or (value["error"] is not None and (type(value["error"]) is not str or value["error"] not in CODES))
            or (value["debug"] is not None and type(value["debug"]) is not str)):
        raise ContractError("Incomplete typed storage result")
    if value["ok"] != (value["error"] is None) or (not value["ok"] and value["value"] is not None):
        raise ContractError("Inconsistent storage outcome")
    data=value["value"]
    if value["ok"] and kind=="key" and type(data) is not str:
        raise ContractError("Missing key getter")
    if value["ok"] and kind=="put":
        if (type(data) is not dict or set(data)!={"size","mode","content_type","metadata"}
                or type(data["size"]) is not int or not 0<=data["size"]<=5*1024**3
                or type(data["mode"]) is not int or data["mode"] not in [0,1]
                or type(data["content_type"]) is not str or type(data["metadata"]) is not list
                or any(type(p) is not list or len(p)!=2 or any(type(s) is not str for s in p) for p in data["metadata"])):
            raise ContractError("Incomplete PutOptions getters")
    if value["ok"] and kind=="read":
        if (type(data) is not dict or set(data)!={"seconds","nanos","disposition"}
                or type(data["seconds"]) is not int or not 1<=data["seconds"]<=604800
                or type(data["nanos"]) is not int or data["nanos"]!=0
                or (data["disposition"] is not None and type(data["disposition"]) is not str)):
            raise ContractError("Incomplete ReadUrlOptions getters")
    if value["ok"] and kind=="url" and type(data) is not str:
        raise ContractError("Missing ObjectReadUrl getter")
    if kind=="error" and (not value["ok"] or type(data) is not str or value["debug"] is None):
        raise ContractError("Missing value-free error formatting")
    if kind=="metadata" and (not value["ok"] or type(data) is not dict or set(data)!={"key","size","content_type","etag","custom_metadata","last_modified"}):
        raise ContractError("Incomplete ObjectMetadata getters")
    if kind=="runtime":
        state=value["state"]
        if (value["debug"] is not None or type(state) is not dict
                or set(state)!={"calls","source_polls","source_closed","provider_closed","context_ok","events"}
                or type(state["context_ok"]) is not bool or type(state["events"]) is not list
                or any(type(state[k]) is not int or state[k]<0 for k in ["calls","source_polls","source_closed","provider_closed"])):
            raise ContractError("Incomplete Context/stream state")
        for event in state["events"]:
            if (type(event) is not dict or set(event)!={"operation","comment","trace","outcome","source_closed","provider_closed"}
                    or event["operation"] not in ["put","get","head","delete","read_url"]
                    or event["outcome"] not in ["success","cancelled",*CODES]
                    or any(type(event[k]) is not str for k in ["operation","comment","trace","outcome"])
                    or any(type(event[k]) is not int or event[k]<0 for k in ["source_closed","provider_closed"])):
                raise ContractError("Malformed safe storage event")
    return value


def parse_result(returncode, stdout, stderr):
    if type(returncode) is not int or returncode!=0 or type(stdout) is not str or type(stderr) is not str or stderr not in ["",NOTICE]:
        raise ContractError("Storage probe failed or emitted unexpected diagnostics")
    if not stdout.endswith("\n") or stdout.count("\n")!=1 or not stdout.startswith("TEAQL_PROBE_RESULT "):
        raise ContractError("Exactly one LF-framed storage result is required")
    return strict_json(stdout[len("TEAQL_PROBE_RESULT "):-1])


def observe(executable, case, environment=None):
    env=dict(os.environ if environment is None else environment)
    env.update({"TEAQL_LOG_ENDPOINT":"off","TEAQL_TELEMETRY_ENABLED":"false"})
    with tempfile.TemporaryDirectory(prefix="teaql_storage_case_") as owned:
        result=subprocess.run([str(Path(executable).resolve())],input=json.dumps(case["input"])+"\n",
            cwd=owned,env=env,text=True,capture_output=True,timeout=15)
    value=validate_result(parse_result(result.returncode,result.stdout,result.stderr),case)
    return value,{"stdout_sha256":hashlib.sha256(result.stdout.encode()).hexdigest(),
        "stderr_sha256":hashlib.sha256(result.stderr.encode()).hexdigest(),"standard_telemetry_notice":result.stderr==NOTICE}


def reference_hashes():
    return {name:digest(ROOT/".reference/teaql_rs_8_2_0"/name) for name in SOURCES}


def validate_expected(value,cases):
    if not same(cases,canonical_cases()):
        raise ContractError("Complete canonical storage cases are required after import")
    required={"schema","runtime_commit","corpus_sha256","fixture_sha256","source_sha256","observations"}
    if (type(value) is not dict or set(value)!=required or value["schema"]!=SCHEMA or value["runtime_commit"]!=COMMIT
            or value["corpus_sha256"]!=digest(CORPUS) or value["fixture_sha256"]!=digest(FIXTURE)
            or not same(value["source_sha256"],reference_hashes()) or type(value["observations"]) is not dict
            or set(value["observations"])!={case["name"] for case in cases}):
        raise ContractError("A complete exact-source storage receipt is required")
    for case in cases:
        validate_result(value["observations"][case["name"]],case)
    return value["observations"]
