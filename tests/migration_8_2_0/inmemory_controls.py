#!/usr/bin/env python3
"""Exercise valid and corrupted row-engine acceptance inputs, including imports."""

import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from compare_inmemory import (ContractError, HERE, ROOT, checked_json, compare, digest,
                             validate_cases, validate_expected, validate_output)


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def rejected(function, *arguments):
    try:
        function(*arguments)
    except ContractError:
        return
    raise RuntimeError("An imported acceptance helper accepted corrupted input")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=Path, required=True)
    arguments = parser.parse_args()
    commit = checked_json((ROOT / "migration_targets.lock.json").read_text())["runtime"]["commit"]
    corpus_path = HERE / "inmemory_corpus.json"
    document = checked_json(corpus_path.read_text())
    cases = validate_cases(document, commit)
    expected_document = checked_json(arguments.expected.read_text())
    outputs = validate_expected(expected_document, cases, commit, digest(corpus_path))
    require(all(item["equal"] for item in compare(cases, outputs, outputs)), "valid observations must compare")
    rejected(checked_json, '{"name":1,"name":2}')
    rejected(checked_json, '{"number":NaN}')
    rejected(checked_json, '{"number":1e9999}')
    for update in ({"cases": []}, {"runtime_commit": "wrong"}, {"schema": "wrong"}):
        rejected(validate_cases, {**document, **update}, commit)
    duplicate = copy.deepcopy(document)
    duplicate["cases"][1]["name"] = duplicate["cases"][0]["name"]
    rejected(validate_cases, duplicate, commit)
    truncated = copy.deepcopy(document)
    truncated["cases"].pop()
    rejected(validate_cases, truncated, commit)
    for member in ("runtime_commit", "corpus_sha256", "fixture_sha256"):
        broken = {**expected_document, member: "wrong"}
        rejected(validate_expected, broken, cases, commit, digest(corpus_path))
    broken = copy.deepcopy(expected_document)
    broken["observations"][0]["name"] = "wrong"
    rejected(validate_expected, broken, cases, commit, digest(corpus_path))
    broken = copy.deepcopy(expected_document)
    del broken["reference_source_hashes"]["teaql-runtime/src/inmemory_engine/sum.rs"]
    rejected(validate_expected, broken, cases, commit, digest(corpus_path))
    rejected(compare, cases, outputs, outputs[:-1])
    rejected(compare, cases, outputs, outputs + outputs[:1])
    query_index = next(index for index, case in enumerate(cases) if case["input"]["op"] == "query" and outputs[index]["ok"] and outputs[index]["rows"])
    success = outputs[query_index]
    for member in ("ok", "rows", "metadata"):
        broken = copy.deepcopy(success)
        del broken[member]
        rejected(validate_output, broken, "query")
    broken = copy.deepcopy(success)
    broken["metadata"]["result_count"] = True
    rejected(validate_output, broken, "query")
    broken = copy.deepcopy(success)
    broken["metadata"]["timestamps_ordered"] = False
    rejected(validate_output, broken, "query")
    broken = copy.deepcopy(success)
    broken["rows"][0][0][1] = 1
    rejected(validate_output, broken, "query")
    error_index = next(index for index, case in enumerate(cases) if case["input"]["op"] == "query" and not outputs[index]["ok"])
    error = outputs[error_index]
    for update in ({"operand": "secret canary"}, {"code": "MEMORY_UNKNOWN"}, {"display": "secret canary"}):
        broken = copy.deepcopy(error)
        broken["error"].update(update)
        rejected(validate_output, broken, "query")
    wrong_carrier = copy.deepcopy(outputs)
    wrong_carrier[query_index]["rows"][0][0][1] = "F64(0.0)"
    require(not all(item["equal"] for item in compare(cases, outputs, wrong_carrier)),
            "a different Value carrier must fail even when numerically close")

    # The imported checks above run under the invoking optimization setting.
    # Both CLI modes additionally reject incomplete and altered probe output.
    with tempfile.TemporaryDirectory(prefix="teaql_cpp_inmemory_controls_") as directory:
        owned = Path(directory)
        executable = owned / "probe"
        retained = owned / "responses.json"
        executable.write_text(f"#!{sys.executable}\nimport json, pathlib, sys\nsys.stdin.read()\nfor value in json.loads(pathlib.Path({str(retained)!r}).read_text()):\n    print(json.dumps(value))\n")
        executable.chmod(0o700)
        for optimize in (False, True):
            command = [sys.executable, *(["-O"] if optimize else []), str(HERE / "compare_inmemory.py"),
                       "--cpp", str(executable), "--expected", str(arguments.expected.resolve())]
            for label, responses, expected_code in (("valid", outputs, 0), ("missing", [], 1),
                    ("truncated", outputs[:-1], 1), ("changed_carrier", wrong_carrier, 1)):
                retained.write_text(json.dumps(responses))
                step = subprocess.run(command, text=True, capture_output=True, timeout=30)
                require(step.returncode == expected_code, f"CLI {label} validation failed under optimize={optimize}: {step.stderr}")
    print(f"Public row acceptance controls passed; imported optimization={sys.flags.optimize}; both CLI modes verified")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
