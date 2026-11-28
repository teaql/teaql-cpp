#!/usr/bin/env python3
"""Positive and negative controls for imported and CLI JSON acceptance gates."""

from copy import deepcopy
import json
import math
from pathlib import Path
import subprocess
import sys
import tempfile
from unittest.mock import patch

import compare_model_json as gate
import run_model_json_oracle as oracle


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def reject(name, operation):
    try:
        operation()
    except gate.ContractError:
        return
    raise RuntimeError(f"Invalid acceptance input was admitted: {name}")


def main():
    case = {"name": "control", "entity": "WireProbe", "profile": "camel", "payload": "{}"}
    document = {"schema": "teaql.cpp.model_json_corpus.v1", "cases": [case]}
    require(gate.validate_cases(document) == [case], "Valid corpus rejected")
    mutations = [
        {"schema": "unknown", "cases": [case]},
        {"schema": document["schema"], "cases": []},
        {"schema": document["schema"], "cases": {}},
        {"schema": document["schema"], "cases": [case, deepcopy(case)]},
    ]
    for member, value in (("name", " "), ("name", 1), ("entity", "wrong"),
                          ("profile", "wrong"), ("payload", {}), ("extra", True)):
        bad = deepcopy(document)
        bad["cases"][0][member] = value
        mutations.append(bad)
    for index, bad in enumerate(mutations):
        reject(f"corpus mutation {index}", lambda: gate.validate_cases(bad))
    for text in ('{"a":1,"a":2}', 'NaN', 'Infinity', '1e9999', '{'):
        reject("strict harness JSON", lambda: gate.checked_json(text))
    good = {"ok": True, "value": {"value": True}}
    error = {"ok": False, "error": {
        "code": "WIRE_INVALID_TYPE", "instancePath": "/member/0", "expectedKind": "integer",
        "location": [{"kind": "property", "name": "member"}, {"kind": "index", "index": 0}],
    }}
    require(gate.validate_output(good) is good, "Valid result rejected")
    require(gate.validate_output(error) is error, "Valid error rejected")
    invalid_outputs = [
        {"ok": 1, "value": {}}, {"ok": True, "value": []},
        {"ok": True, "value": {}, "error": {}}, {"ok": False, "error": {}},
    ]
    for member, value in (("code", "unknown"), ("location", "bad"),
                          ("location", [{"kind": "index", "index": True}]),
                          ("location", [{"kind": "index", "index": -1}]),
                          ("location", [{"kind": "property"}]),
                          ("location", ["member"]), ("location", [{"kind": "wrong"}]),
                          ("expectedKind", False), ("instancePath", [])):
        bad = deepcopy(error)
        bad["error"][member] = value
        invalid_outputs.append(bad)
    for bad in invalid_outputs:
        reject("probe response", lambda: gate.validate_output(bad))
    require(gate.equivalent(good, deepcopy(good)), "Identical values differ")
    for first, second in ((True, 1), (1, 1.0), (0.0, -0.0), (math.inf, math.inf),
                           ({"a": 1}, {"b": 1}), ([1], [1, 2])):
        require(not gate.equivalent(first, second), "Comparison erased a material difference")
    reject("missing outcomes", lambda: gate.compare([case], [], []))
    mismatch = {"ok": True, "value": {"value": 1}}
    require(not gate.compare([case], [good], [mismatch])[0]["equal"], "Mismatch admitted")
    sample_lock = 'version = 4\n[[package]]\nname = "package"\nversion = "1.0"\nchecksum = "hash"\n'
    require(len(oracle.identities(sample_lock)) == 1, "Valid dependency identity rejected")
    require(oracle.identities(sample_lock) != oracle.identities(sample_lock.replace('"hash"', '"other"')),
            "Dependency checksum was ignored")
    for lock in ("", '[[package]]\nname = "p"\n', sample_lock + sample_lock,
                 sample_lock.replace('name = "package"', 'name = 7'),
                 sample_lock.replace('name = "package"', 'name = "package"\nname = "other"')):
        reject("invalid dependency identity", lambda: oracle.identities(lock))
    with tempfile.TemporaryDirectory(prefix="teaql_model_json_controls_") as directory:
        owned = Path(directory)
        corpus = owned / "cases.json"
        corpus.write_text(json.dumps(document))
        programs = {}
        bodies = {
            "good": "print(json.dumps({'ok':True,'value':{'value':True}}))",
            "different": "print(json.dumps({'ok':True,'value':{'value':1}}))",
            "missing": "pass",
            "malformed": "print('not JSON')",
            "exit": "sys.exit(3)",
        }
        for name, body in bodies.items():
            program = owned / (name + ".py")
            program.write_text("#!" + sys.executable + "\nimport json,sys\nfor line in sys.stdin:\n    " + body + "\n")
            program.chmod(0o700)
            programs[name] = program
        require(gate.run_probe([str(programs["good"])], [case]) == [good], "Valid probe failed")
        for name in ("missing", "malformed", "exit"):
            reject("broken probe process", lambda: gate.run_probe([str(programs[name])], [case]))
        for name in programs:
            command = [sys.executable]
            if sys.flags.optimize:
                command.append("-O")
            command += [str(Path(gate.__file__)), "--cases", str(corpus), "--rust",
                        str(programs["good"]), "--cpp", str(programs[name])]
            result = subprocess.run(command, capture_output=True, text=True)
            require((result.returncode == 0) == (name == "good"), "CLI accepted an invalid outcome")
        (owned / "migration_targets.lock.json").write_text(json.dumps({
            "runtime": {"reference": "reference", "commit": "expected"},
        }))
        for outputs in (("different\n", ""), ("expected\n", " M tracked_source\n")):
            with patch.object(oracle, "ROOT", owned), patch.object(oracle.subprocess, "check_output", side_effect=outputs):
                reject("unlocked or dirty reference", lambda: oracle.run(owned / "cpp", owned / "evidence"))
        with patch.object(oracle, "ROOT", owned), \
                patch.object(oracle.subprocess, "check_output", side_effect=("expected\n", "", "")), \
                patch.object(oracle, "digest", return_value="fixture-hash"), \
                patch.object(oracle.tempfile, "TemporaryDirectory", side_effect=OSError("temporary allocation failed")):
            try:
                oracle.run(owned / "cpp", owned / "evidence")
            except OSError as failure:
                require(str(failure) == "temporary allocation failed", "Original setup failure was hidden")
            else:
                raise RuntimeError("Temporary allocation failure was accepted")
        receipt = json.loads((owned / "evidence/model_json_differential.json").read_text())
        require(receipt["disposable_outputs_removed"], "Failed directory creation invented retained artifacts")
    print(f"Model JSON acceptance controls passed; optimize={sys.flags.optimize}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
