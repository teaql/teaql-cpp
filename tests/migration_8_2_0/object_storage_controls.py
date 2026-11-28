#!/usr/bin/env python3
"""Reject corrupt storage acceptance inputs under ordinary and optimized Python."""
import copy
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import object_storage_contract as c


def rejects(callback):
    try:
        callback()
    except (c.ContractError, ValueError, TypeError, KeyError):
        return
    raise RuntimeError("Corrupt storage input was accepted")


def main():
    root=c.ROOT/"measurements/migration/2026_11_23_rust_8_2_0/object_storage_original"
    corpus=c.strict_json(c.CORPUS.read_text())
    cases=c.validate_corpus(corpus)
    good=c.strict_json((root/"original_observations.json").read_text())
    c.validate_expected(good,cases)
    bad_corpora=[]
    for change in [lambda x:x.pop("schema"),lambda x:x.update(schema="old"),
                   lambda x:x["cases"].pop(),lambda x:x["cases"].append(x["cases"][0]),
                   lambda x:x["cases"].reverse(),lambda x:x["cases"][0].update(name="invented"),
                   lambda x:x["cases"][1]["input"].update(value="invented"),
                   lambda x:x.update(extra=1),lambda x:x["cases"][0]["input"].update(extra=True)]:
        value=copy.deepcopy(corpus);change(value);bad_corpora.append(value)
    bad_corpora += [None,[],False,1,{}, {"schema":corpus["schema"],"cases":[]}]
    for value in bad_corpora:
        rejects(lambda:c.validate_corpus(value))

    bad_receipts=[]
    for key in good:
        value=copy.deepcopy(good);value.pop(key);bad_receipts.append(value)
    for key in ["schema","runtime_commit","corpus_sha256","fixture_sha256"]:
        value=copy.deepcopy(good);value[key]="invented";bad_receipts.append(value)
    for key in ["source_sha256","observations"]:
        value=copy.deepcopy(good);value[key].pop(next(iter(value[key])));bad_receipts.append(value)
    value=copy.deepcopy(good);value["observations"]["invented"]={};bad_receipts.append(value)
    for key in ["ok","error","debug","value"]:
        value=copy.deepcopy(good);value["observations"]["key_2"].pop(key);bad_receipts.append(value)
    for field,value in [("ok",1),("error","invented"),("debug",False),("value",[]),("ok",False)]:
        bad=copy.deepcopy(good);bad["observations"]["key_2"][field]=value;bad_receipts.append(bad)
    for field,value in [("source_closed",True),("calls",-1),("context_ok",1),("events",None)]:
        bad=copy.deepcopy(good);bad["observations"]["success_get_bytes"]["state"][field]=value;bad_receipts.append(bad)
    for field,value in [("outcome","invented"),("operation","invented"),("source_closed",True),("comment",None)]:
        bad=copy.deepcopy(good);bad["observations"]["success_get_bytes"]["state"]["events"][0][field]=value;bad_receipts.append(bad)
    for field,value in [("size",True),("mode",True),("content_type",1),("metadata",[["missing"]])]:
        bad=copy.deepcopy(good);bad["observations"]["put_size_0_0"]["value"][field]=value;bad_receipts.append(bad)
    for field,value in [("seconds",True),("nanos",True),("disposition",[])]:
        bad=copy.deepcopy(good);bad["observations"]["read_default"]["value"][field]=value;bad_receipts.append(bad)
    for value in bad_receipts:
        rejects(lambda:c.validate_expected(value,cases))

    spec=importlib.util.spec_from_file_location("imported_storage_contract",c.HERE/"object_storage_contract.py")
    imported=importlib.util.module_from_spec(spec);spec.loader.exec_module(imported)
    imported.validate_expected(good,imported.validate_corpus(corpus))
    for value in bad_corpora:
        rejects(lambda:imported.validate_corpus(value))
    for value in bad_receipts:
        rejects(lambda:imported.validate_expected(value,cases))
    rejects(lambda:imported.validate_expected(good,cases[:-1]))

    valid='TEAQL_PROBE_RESULT {"value":"literal\u2028separator\u0085"}\n'
    c.parse_result(0,valid,"")
    protocols=[(1,valid,""),(True,valid,""),(0,valid,"secret"),(0,valid+valid,""),
               (0,valid[:-1],""),(0,"prefix"+valid,""),(0,"TEAQL_PROBE_RESULT {}\nextra", ""),
               (0,'TEAQL_PROBE_RESULT {"x":NaN}\n',""),(0,'TEAQL_PROBE_RESULT {"x":1,"x":2}\n',""),
               (0,valid, c.NOTICE+c.NOTICE),(0,'TEAQL_PROBE_RESULT {"x":Infinity}\n',"")]
    for args in protocols:
        rejects(lambda:c.parse_result(*args))
        rejects(lambda:imported.parse_result(*args))
    unit_log=(root/"original_tests.log").read_text()
    imported.validate_tests_log(unit_log)
    for raw in [unit_log.replace('3 passed','0 passed').replace('2 passed','0 passed'),
                unit_log.replace('context_and_error_semantics','invented'),
                unit_log.replace('0 failed','1 failed'),unit_log+unit_log,unit_log+c.NOTICE+c.NOTICE]:
        rejects(lambda:imported.validate_tests_log(raw))
    with tempfile.TemporaryDirectory(prefix="teaql_storage_controls_") as directory:
        owned=Path(directory);marker=owned/"executed";candidate=owned/"candidate.py"
        candidate.write_text('#!/usr/bin/env python3\nfrom pathlib import Path\nPath('+repr(str(marker))+').write_text("executed")\n')
        candidate.chmod(0o700)
        for i,value in enumerate(bad_receipts[:6]):
            bad=owned/"bad.json";bad.write_text(json.dumps(value))
            command=[sys.executable,*(["-O"] if sys.flags.optimize else []),
                     str(c.HERE/"compare_object_storage.py"),"--cpp",str(candidate),"--expected",str(bad)]
            result=subprocess.run(command,cwd=owned,text=True,capture_output=True,timeout=15)
            if result.returncode==0 or marker.exists():
                raise RuntimeError("CLI preflight executed a candidate or accepted a corrupt receipt")
    print(json.dumps({"corrupt_corpora":len(bad_corpora),"corrupt_receipts":len(bad_receipts),
                      "corrupt_protocols":len(protocols),"imported_validations":True,"cli_preflight_rejections":6,
                      "ordinary_or_optimized":sys.flags.optimize,"original_unit_log_validated":True}))


if __name__=="__main__":
    main()
