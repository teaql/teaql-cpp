#!/usr/bin/env python3
"""Qualify formatter input, original-record and execution checks without asserts."""
import argparse
import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import human_sql_formatter_contract as c


def rejects(callback):
    try:
        callback()
    except (c.ContractError, ValueError, TypeError, KeyError, OSError):
        return
    raise RuntimeError("Corrupt formatter input or output was admitted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    corpus = c.strict_json(c.CORPUS.read_text())
    cases = c.validate_corpus(corpus)
    original = c.strict_json(args.expected.read_text())
    expected = c.validate_expected(original, cases)
    spec = importlib.util.spec_from_file_location("human_sql_formatter_contract_imported", Path(c.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    bad_corpora = [None, [], {}, True]
    for change in [lambda x: x.update(runtime_commit="0"*40), lambda x: x["cases"].pop(),
                   lambda x: x["cases"].reverse(), lambda x: x["cases"][0]["input"].update(outcome=True)]:
        value = copy.deepcopy(corpus)
        change(value)
        bad_corpora.append(value)
    bad_records = [None, [], {}, True]
    for change in [lambda x: x.update(schema="invented"), lambda x: x.update(runtime_commit="0"*40),
                   lambda x: x.update(corpus_sha256="0"*64), lambda x: x.update(fixture_sha256="0"*64),
                   lambda x: x["source_sha256"].clear(), lambda x: x["observations"].pop(),
                   lambda x: x["observations"].reverse(),
                   lambda x: x["observations"][0].update(source_intact=False),
                   lambda x: x["observations"][0].update(name="invented"),
                   lambda x: x["observations"][0].update(text="unbound timestamp"),
                   lambda x: x["observations"][0].update(text="[<timestamp>]-[RAW_SQL_MUST_NOT_RENDER")]:
        value = copy.deepcopy(original)
        change(value)
        bad_records.append(value)
    for module in [c, imported]:
        module.validate_corpus(corpus)
        module.validate_expected(original, cases)
        for value in bad_corpora:
            rejects(lambda: module.validate_corpus(value))
        for value in bad_records:
            rejects(lambda: module.validate_expected(value, cases))
        for raw in ['{"x":1,"x":2}', 'NaN', '{"x":Infinity}', '{']:
            rejects(lambda: module.strict_json(raw))
    flags = ["-O"] if sys.flags.optimize else []
    with tempfile.TemporaryDirectory(prefix="teaql_human_sql_formatter_controls_") as directory:
        owned = Path(directory)
        marker = owned/"executed"
        program = owned/"probe"
        values = owned/"values.json"
        values.write_text(json.dumps({item["name"]: item for item in expected}, ensure_ascii=False))
        source = ("#!/usr/bin/env python3\nimport json,sys\nfrom pathlib import Path\n"
                  +"Path("+repr(str(marker))+").write_text('called')\n"
                  +"values=json.loads(Path("+repr(str(values))+").read_text())\n"
                  +"for line in sys.stdin:\n case=json.loads(line)\n value=dict(values[case['name']])\n"
                  +" value['text']=value['text'].replace('[<timestamp>]','[2000-01-02 03:04:05.678]',1)\n"
                  +" print(json.dumps(value,ensure_ascii=False))\n")
        program.write_text(source)
        program.chmod(0o700)
        bad = owned/"bad.json"
        bad.write_text("{}")
        duplicate = owned/"duplicate.json"
        duplicate.write_text('{"schema":1,"schema":2}')
        result = owned/"result.json"
        command = [sys.executable, *flags, str(c.ROOT/"tests/migration_8_2_0/compare_human_sql_formatter.py"),
                   "--cpp", str(program), "--expected", str(args.expected.resolve()), "--report", str(result)]
        invalid = [command+["--corpus", str(bad)], command+["--expected", str(bad)],
                   command+["--expected", str(duplicate)]]
        for argv in invalid:
            step = subprocess.run(argv, capture_output=True, text=True)
            c.require(step.returncode != 0 and not marker.exists() and not result.exists(),
                      "Invalid formatter CLI input executed or published")
        for module in [c, imported]:
            rejects(lambda: module.observe(program, cases[:-1]))
            c.require(not marker.exists(), "Invalid imported input executed the probe")
            c.require(module.observe(program, cases) == expected, "The exact valid formatter protocol failed")
            marker.unlink()
        step = subprocess.run(command, capture_output=True, text=True)
        c.require(step.returncode == 0 and marker.exists()
                  and json.loads(result.read_text())["matched"] == len(cases), "Valid formatter comparison failed")
        marker.unlink()
        result.unlink()
        first_name = cases[0]["name"]
        changed = source.replace(" print(json.dumps", " if case['name']=="+repr(first_name)+": value['text']+=' CORRUPTED'\n print(json.dumps")
        program.write_text(changed)
        step = subprocess.run(command, capture_output=True, text=True)
        c.require(step.returncode != 0 and marker.exists()
                  and json.loads(result.read_text())["matched"] == len(cases)-1,
                  "A changed actual formatter result was not rejected")
        marker.unlink()
        step = subprocess.run(command, capture_output=True, text=True)
        c.require(step.returncode != 0 and not marker.exists(), "Existing formatter evidence was overwritten")
        for mode in ["missing", "normalized_timestamp", "source_mutation"]:
            if mode == "missing":
                bad_source = source.replace(" print(json.dumps(value,ensure_ascii=False))", " pass")
            elif mode == "normalized_timestamp":
                bad_source = source.replace("'[2000-01-02 03:04:05.678]'", "'[<timestamp>]'")
            else:
                bad_source = source.replace(" print(json.dumps", " value['source_intact']=False\n print(json.dumps")
            program.write_text(bad_source)
            for module in [c, imported]:
                rejects(lambda: module.observe(program, cases))
    c.require(not owned.exists(), "The owned formatter control directory remains")
    print(json.dumps({"optimized": sys.flags.optimize, "canonical_cases": len(cases),
        "invalid_corpora": len(bad_corpora), "invalid_records": len(bad_records),
        "invalid_cli_before_execution": len(invalid), "invalid_protocols_per_helper": 3,
        "changed_actual_output_rejected": True, "direct_and_imported_helpers": True,
        "owned_controls_removed": True}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, RuntimeError) as error:
        raise SystemExit("Human SQL formatter controls rejected: "+str(error)) from error
