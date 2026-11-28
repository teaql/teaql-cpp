#!/usr/bin/env python3
"""Reject corrupt HTTP corpora, receipts and protocol output before execution."""
import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import http_capability_contract as contract
import run_http_capability_original_tests as original_tests


def reject(callback, label):
    try:
        callback()
    except (ValueError, TypeError, KeyError):
        return
    raise RuntimeError("Corrupt HTTP evidence accepted: " + label)


def main():
    specification=importlib.util.spec_from_file_location("imported_http_contract",contract.__file__)
    imported=importlib.util.module_from_spec(specification)
    specification.loader.exec_module(imported)
    valid=contract.strict_json(contract.CORPUS.read_text())
    cases=contract.validate_corpus(valid)
    path=contract.ROOT/"measurements/migration/2026_11_23_rust_8_2_0/http_capability_original/original_observations.json"
    receipt=contract.strict_json(path.read_text())
    contract.validate_expected(receipt,cases)
    bad_corpora=[]
    for kind in range(16):
        value=copy.deepcopy(valid);item=value["cases"][0]["input"]
        if kind==0:value["schema"]="old"
        elif kind==1:value["cases"].pop()
        elif kind==2:value["cases"][-1]=copy.deepcopy(value["cases"][0])
        elif kind==3:item["method"]=True
        elif kind==4:item["profile"]=False
        elif kind==5:item["path"]=0
        elif kind==6:item["headers"]="headers"
        elif kind==7:item["headers"][0][0]=False
        elif kind==8:item["body"]=[True]
        elif kind==9:item["content_type"]=True
        elif kind==10:item["intent_kind"]=False
        elif kind==11:item["retry"]=False
        elif kind==12:item["parent"]=False
        elif kind==13:item["kind"]="unknown"
        elif kind==14:value["cases"].reverse()
        else:value["extra"]=True
        bad_corpora.append(value)
    bad_receipts=[]
    first=cases[0]["name"]
    for kind in range(40):
        value=copy.deepcopy(receipt);observations=value["observations"]
        call=observations[first];response=observations["response_s200_a1"]
        execution=observations["execute_ready"]
        if kind==0:value["schema"]="old"
        elif kind==1:value["runtime_commit"]="0"*40
        elif kind==2:value["corpus_sha256"]="0"*64
        elif kind==3:value["fixture_sha256"]="0"*64
        elif kind==4:value["source_sha256"][contract.SOURCES[0]]="0"*64
        elif kind==5:value["source_sha256"].pop(contract.SOURCES[0])
        elif kind==6:observations.pop(first)
        elif kind==7:observations["unexpected"]=call
        elif kind==8:call["ok"]=1
        elif kind==9:call["debug"]=0
        elif kind==10:call["data"]["method"]=True
        elif kind==11:call["data"]["headers"]=False
        elif kind==12:call["data"]["body"]=[True]
        elif kind==13:call["data"]["content_type"]=True
        elif kind==14:call["data"]["intent_kind"]=False
        elif kind==15:call["data"]["retry"]=False
        elif kind==16:call["trace"][0]["kind"]=True
        elif kind==17:call["trace"][0]["id"]=False
        elif kind==18:call["projection"]="invalid JSON"
        elif kind==19:observations["profile_0"]["error"]=0
        elif kind==20:observations["profile_0"]["data"]={}
        elif kind==21:response["status"]=False
        elif kind==22:response["attempts"]=True
        elif kind==23:response["body"]=[True]
        elif kind==24:response["text_ok"]=0
        elif kind==25:response["json_ok"]=0
        elif kind==26:response["text"]=False
        elif kind==27:response["json"]=float("nan")
        elif kind==28:execution["lookup"]=0
        elif kind==29:execution["calls"]=True
        elif kind==30:execution["polls"]=9
        elif kind==31:execution["closed"]=False
        elif kind==32:execution["context_ok"]=0
        elif kind==33:execution["token_cancelled"]=0
        elif kind==34:execution["outcomes"]=["unknown"]
        elif kind==35:observations["control_0"]["control"]=0
        elif kind==36:call["data"]["headers"][0]=[False,"text"]
        elif kind==37:call["error"]="unsafe cause"
        elif kind==38:response["extra"]=True
        else:value["extra"]=True
        bad_receipts.append(value)
    sample=receipt["observations"][first]
    stdout="TEAQL_PROBE_RESULT "+json.dumps(sample)+"\n"
    bad_protocols=[(False,stdout,""),(1,stdout,""),(0,"",""),(0,stdout+stdout,""),
        (0,stdout[:-1],""),(0,stdout,"unknown diagnostic"),(0,stdout,"AddressSanitizer: failure"),
        (0,stdout,"runtime error: failure"),(0,stdout,contract.NOTICE*2),(0,None,""),(0,stdout,None),
        (0,'TEAQL_PROBE_RESULT {"x":1,"x":2}\n',""),(0,'TEAQL_PROBE_RESULT {"x":NaN}\n',""),
        (0,'TEAQL_PROBE_RESULT []\n',"")]
    unicode_case=next(case for case in cases if case["name"]=="nonblank_path_30")
    unicode_stdout="TEAQL_PROBE_RESULT "+json.dumps(receipt["observations"][unicode_case["name"]],ensure_ascii=False)+"\n"
    if "\u2028" not in unicode_stdout:raise RuntimeError("Unicode line-separator control is missing")
    for helper in [contract,imported]:
        helper.validate_corpus(valid);helper.validate_expected(receipt,cases)
        helper.validate_result(helper.parse_result(0,stdout,""),cases[0])
        helper.validate_result(helper.parse_result(0,stdout,contract.NOTICE),cases[0])
        helper.validate_result(helper.parse_result(0,unicode_stdout,""),unicode_case)
        if helper.same({"count":1},{"count":True}):raise RuntimeError("Boolean and integer evidence compared equal")
        for index,value in enumerate(bad_corpora):reject(lambda value=value:helper.validate_corpus(value),"corpus "+str(index))
        for index,value in enumerate(bad_receipts):reject(lambda value=value:helper.validate_expected(value,cases),"receipt "+str(index))
        for index,value in enumerate(bad_protocols):reject(lambda value=value:helper.validate_result(helper.parse_result(*value),cases[0]),"protocol "+str(index))
        for incomplete in [[],cases[:-1],list(reversed(cases))]:reject(lambda value=incomplete:helper.validate_expected(receipt,value),"incomplete imported cases")
        reject(lambda:helper.strict_json('{"x":NaN}'),"nonfinite JSON")
        reject(lambda:helper.strict_json('{"x":1,"x":2}'),"duplicate JSON")
        reject(lambda:helper.json_value(float("inf")),"imported nonfinite output")
        reject(lambda:helper.json_value({False:"value"}),"imported non-string JSON key")
    unit_spec=importlib.util.spec_from_file_location("imported_http_original_tests",original_tests.__file__)
    unit_import=importlib.util.module_from_spec(unit_spec);unit_spec.loader.exec_module(unit_import)
    raw=(contract.ROOT/"measurements/migration/2026_11_23_rust_8_2_0/http_capability_original_tests/original_tests_initial.log").read_text()
    for helper in [original_tests,unit_import]:
        helper.validate_tests_log(raw)
        for bad in [raw.replace("4 passed; 0 failed","3 passed; 1 failed"),raw+contract.NOTICE,
                    raw.replace(" ... ok"," ... FAILED",1),raw.replace(" ... ok"," ... ignored",1),
                    raw+"test http::tests::unexpected ... ok\n"]:
            reject(lambda value=bad:helper.validate_tests_log(value),"imported original-unit receipt")
    with tempfile.TemporaryDirectory(prefix="teaql_http_controls_") as directory:
        owned=Path(directory);marker=owned/"executed";fake=owned/"candidate"
        fake.write_text("#!/usr/bin/env python3\nfrom pathlib import Path\nPath("+repr(str(marker))+").touch()\n")
        fake.chmod(0o700)
        for value in bad_receipts[:6]:
            expected=owned/"expected.json";expected.write_text(json.dumps(value))
            argv=[sys.executable]+(["-"+"O"*sys.flags.optimize] if sys.flags.optimize else [])
            argv += [str(contract.HERE/"compare_http_capability.py"),"--cpp",str(fake),"--expected",str(expected)]
            result=subprocess.run(argv,text=True,capture_output=True,timeout=15)
            if result.returncode==0 or marker.exists():raise RuntimeError("Corrupt receipt reached candidate execution")
    print("HTTP controls: 16 corpora, 40 receipts, 14 protocols rejected directly and after import; Unicode LF framing accepted; six CLI preflight failures")


if __name__=="__main__":
    main()
