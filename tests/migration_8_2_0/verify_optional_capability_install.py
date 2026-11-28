#!/usr/bin/env python3
"""Relocate a completed SDK and qualify canonical capability consumers independently."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as ET

import http_capability_contract as http
import object_storage_contract as storage

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/"scripts"))
from verify_module_consumers import canonical_body

PACKAGES=["teaql_memory","teaql_async","teaql_core","teaql_data_service",
          "teaql_sql","teaql_runtime","teaql_provider_sqlite"]
FIXTURE=Path(__file__).resolve().parent/"optional_capability_consumer"


def need(condition,message):
    if not condition:raise RuntimeError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def directory_bytes(path):
    return sum(p.stat().st_size for p in path.rglob("*") if p.is_file() and not p.is_symlink())


def prepared_inputs(build):
    values={}
    for kind,stem,contract in [("http","http_capability",http),("storage","object_storage",storage)]:
        source=ROOT/"tests/migration_8_2_0"/(stem+"_probe.cpp")
        prepared=build/"modules/consumers"/("optional_"+stem+"_8_2_0_probe.cpp")
        text=prepared.read_text();parts=text.split("// TEAQL canonical consumer begin\n")
        need(len(parts)==2 and re.findall(r"^import (\w+);",parts[0],re.M)==["teaql_runtime"],"Prepared capability must import exactly its runtime owner")
        need(canonical_body(source.read_text())==canonical_body(parts[1]),"Canonical capability body was changed")
        need(not re.search(r'^\s*#\s*include\s*[<"]teaql/',text,re.M),"An imported probe retained producer declarations")
        corpus=contract.validate_corpus(contract.strict_json(contract.CORPUS.read_text()))
        expected_path=ROOT/"measurements/migration/2026_11_23_rust_8_2_0"/(stem+"_original/original_observations.json")
        expected=contract.validate_expected(contract.strict_json(expected_path.read_text()),corpus)
        values[kind]=(source,prepared,contract,corpus,expected_path,expected)
    native_fixture=ROOT/"tests/parity/fixture_value.hpp"
    imported_fixture=build/"modules/consumers/tests/parity/fixture_value.hpp"
    need(canonical_body(native_fixture.read_text())==canonical_body(imported_fixture.read_text()),"Canonical helper body was changed")
    return values,imported_fixture


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir",type=Path,default=ROOT/"build_modules_native")
    parser.add_argument("--report-directory",type=Path,required=True)
    args=parser.parse_args();build=args.build_dir.resolve();evidence=args.report_directory.resolve()
    need(os.environ.get("CC") and os.environ.get("CXX"),"Activate the locked toolchain")
    need(build==(ROOT/"build_modules_native").resolve(),"Use the stable pinned native module producer")
    need("TEAQL_ENABLE_MODULES:BOOL=ON" in (build/"CMakeCache.txt").read_text(),"Producer modules are not enabled")
    need(not (evidence/"report.json").exists(),"Inspect existing installation evidence before replacing it")
    values,fixture=prepared_inputs(build)
    archives={}
    for package in PACKAGES:
        module=build/"modules"/("lib"+package+"_module.a")
        need(module.is_file(),"Wait for all seven facade archives to finish")
        archives[module.name]=digest(module)
        if package!="teaql_async":
            archive=build/package/("lib"+package+".a");need(archive.is_file(),"Missing canonical producer archive")
            archives[archive.name]=digest(archive)
    evidence.mkdir(parents=True,exist_ok=True)
    report={"schema":"teaql.cpp.optional_capability_install.v1","commands":[],"archives_sha256":archives,
            "fixture_sha256":{str(p.relative_to(ROOT)):digest(p) for p in FIXTURE.iterdir() if p.is_file()},
            "probe_body_sha256":{k:hashlib.sha256(canonical_body(v[0].read_text()).encode()).hexdigest() for k,v in values.items()},
            "whole_goal_complete":False,"free_bytes_before":shutil.disk_usage(ROOT).free}
    code=1;owned=None

    def run(name,argv,negative=None):
        start=time.monotonic();log=evidence/(name+".log")
        with log.open("w") as output:
            result=subprocess.run(argv,stdout=output,stderr=subprocess.STDOUT,
                env={**os.environ,"TEAQL_LOG_ENDPOINT":"off","TEAQL_TELEMETRY_ENABLED":"false"})
        row={"name":name,"argv":list(map(str,argv)),"exit_code":result.returncode,
             "seconds":round(time.monotonic()-start,3),"log_sha256":digest(log)}
        report["commands"].append(row)
        if negative:
            text=log.read_text()
            need(result.returncode!=0 and negative in text and "no member named" in text,"Core-only negative did not fail for the required missing capability")
            row["expected_negative"]=negative
        else:need(result.returncode==0,"Installed step failed: "+name)
        return log

    try:
        with tempfile.TemporaryDirectory(prefix="teaql_optional_capability_sdk_") as temporary:
            owned=Path(temporary);report["owned_directory"]=str(owned)
            try:
                original=owned/"original_sdk";sdk=owned/"relocated_sdk"
                run("install",["cmake","--install",str(build),"--prefix",str(original)])
                original.rename(sdk)
                for path in sdk.rglob("*.cmake"):
                    need(not any(name in path.read_text() for name in [str(ROOT),str(build),str(original)]),"Producer/original paths leaked into installed metadata")
                need(not any(p.suffix in {".pcm",".bmi",".gcm"} for p in sdk.rglob("*")),"Do not distribute producer BMIs")
                installed_archives={p.name:digest(p) for p in sdk.rglob("*.a")}
                need(installed_archives==archives,"Installed archives differ from the completed producer")
                source=owned/"consumer_source";shutil.copytree(FIXTURE,source)
                probes=source/"probes";probes.mkdir()
                helper=probes/"tests/parity/fixture_value.hpp";helper.parent.mkdir(parents=True);shutil.copyfile(fixture,helper)
                for kind,(native,prepared,*_) in values.items():
                    header=native.read_text().replace('#include "../parity/fixture_value.hpp"','#include "tests/parity/fixture_value.hpp"')
                    need(canonical_body(header)==canonical_body(native.read_text()),"Header probe body changed during relocation")
                    (probes/(kind+"_headers.cpp")).write_text(header)
                    shutil.copyfile(prepared,probes/(kind+"_modules.cpp"))
                report["consumer_source_sha256"]={str(p.relative_to(source)):digest(p) for p in source.rglob("*") if p.is_file()}
                report["modes"]={}
                for mode in ["headers","modules"]:
                    current=owned/("build_"+mode)
                    run(mode+"_configure",["cmake","-S",str(source),"-B",str(current),"-G","Ninja",
                        "-DCMAKE_TOOLCHAIN_FILE="+str(ROOT/"scripts/toolchains/clang_native.cmake"),
                        "-DCMAKE_PREFIX_PATH="+str(sdk),"-DCMAKE_BUILD_TYPE=Debug","-DCMAKE_CXX_FLAGS_DEBUG=-g0",
                        "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON","-DTEAQL_CONSUME_MODULES="+("ON" if mode=="modules" else "OFF"),
                        "-DSQLite3_INCLUDE_DIR="+str(ROOT/".tools/toolchains/sqlite-3.53.2/include"),
                        "-DSQLite3_LIBRARY="+str(ROOT/".tools/toolchains/sqlite-3.53.2/lib_native/libsqlite3.a")])
                    run(mode+"_build",["cmake","--build",str(current),"-j","4"])
                    junit=owned/(mode+".xml")
                    run(mode+"_ctest",["ctest","--test-dir",str(current),"--output-on-failure","--output-junit",str(junit)])
                    tests=list(ET.parse(junit).iter("testcase"))
                    expected_names={"installed_abi",*["installed_http_"+x for x in ["values","cancellation","context","lifetime"]],*["installed_storage_"+x for x in ["values","context","streams","lifetime","telemetry","publication"]]}
                    need(len(tests)==11 and {t.attrib["name"] for t in tests}==expected_names,"Installed test selection changed")
                    need(all(t.find("failure") is None and t.find("error") is None and t.find("skipped") is None for t in tests),"Installed test failed or skipped")
                    shutil.copyfile(junit,evidence/(mode+".xml"))
                    binaries={};differentials={}
                    for kind,(_,_,contract,cases,expected_path,expected) in values.items():
                        binary=current/("optional_"+kind);before=digest(binary);mismatches=[];protocol={}
                        for case in cases:
                            actual,raw=contract.observe(binary,case);protocol[case["name"]]=raw
                            if not contract.same(actual,expected[case["name"]]):mismatches.append({"name":case["name"],"actual":actual,"expected":expected[case["name"]]})
                        need(digest(binary)==before,"Installed candidate changed during observations")
                        result={"matched":len(cases)-len(mismatches),"case_count":len(cases),"mismatches":mismatches,"candidate_sha256":before,
                            "expected_sha256":digest(expected_path),"corpus_sha256":digest(contract.CORPUS),"protocol_outputs":protocol}
                        target=evidence/(mode+"_"+kind+"_differential.json");target.write_text(json.dumps(result,indent=2)+"\n")
                        need(not mismatches,"Installed capability differential mismatched")
                        binaries[kind]=before;differentials[kind]={"matched":len(cases),"receipt_sha256":digest(target)}
                    commands=json.loads((current/"compile_commands.json").read_text())
                    need(all(str(ROOT/"teaql_") not in c["command"] and str(ROOT/"build_") not in c["command"] for c in commands),"Consumer borrowed producer declarations/artifacts")
                    if mode=="modules":
                        ninja=(current/"build.ninja").read_text()
                        for package in PACKAGES:
                            interface=sdk/"share/teaql_cpp/modules"/package/"lib.cppm"
                            need(interface.is_file() and str(interface) in ninja,"Consumer did not build every installed facade")
                        for kind,type_name in [("http","HttpCall"),("storage","ObjectStorage")]:
                            run("negative_core_"+kind,["cmake","--build",str(current),"--target","forbidden_core_"+kind,"-j","2"],negative=type_name)
                    log=run(mode+"_no_work",["cmake","--build",str(current)])
                    need("no work to do" in log.read_text(),"Independent consumer is not incrementally stable")
                    report["modes"][mode]={"ctest_passed":11,"shared_observations":sum(x["matched"] for x in differentials.values()),"binaries_sha256":binaries,
                        "abi_binary_sha256":digest(current/"optional_abi"),"junit_sha256":digest(junit),"differentials":differentials,"producer_declarations_used":False}
                report["distributed_bmis"]=0;report["original_prefix_exists"]=original.exists();report["sdk_relocated"]=True;code=0
            finally:
                report["owned_bytes_before_cleanup"]=directory_bytes(owned)
    except Exception as error:
        report["error"]=str(error)
    finally:
        report.update(exit_code=code,owned_directory_removed=owned is not None and not owned.exists(),free_bytes_after_cleanup=shutil.disk_usage(ROOT).free)
        (evidence/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps({"exit_code":code,"modes":report.get("modes"),"error":report.get("error"),"owned_bytes_removed":report.get("owned_bytes_before_cleanup")}))
    return code


if __name__=="__main__":
    raise SystemExit(main())
