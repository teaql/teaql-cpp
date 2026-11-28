"""Exact-source typed-view observations and optimization-safe admission controls."""
import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from stream_capture_decision_contract import ContractError, same, strict_json

ROOT = Path(__file__).resolve().parents[2]
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
CORPUS = ROOT / "tests/parity/runtime_subtype_corpus_8_2_0.json"
FIXTURE = ROOT / "tests/parity/runtime_subtype_8_2_0_original.rs"
SOURCES = ["teaql-core/src/entity.rs", "teaql-macros/src/derive_impl.rs",
           "teaql-runtime/src/entity_runtime.rs", "teaql-runtime/src/entity_save.rs",
           "teaql-core/tests/inherited_runtime_type.rs",
           "teaql-runtime/tests/inherited_type_identity.rs", "Cargo.lock"]


def require(condition, message):
    if not condition:
        raise ContractError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def reference_hashes():
    return {name: digest(ROOT / ".reference/teaql_rs_8_2_0" / name) for name in SOURCES}


def canonical_cases():
    cases = []
    valid = ["missing", "null", "School", "Academy", "College"]
    invalid = ["PRIVATE-INVALID-SUBTYPE", "__teaql_ambiguous_subtype__", "integer",
               "unsigned", "boolean", "typed_null", "json", "", "academy"]
    for carrier in ["core", "runtime"]:
        for hint in valid + invalid:
            actions = ["plain"]
            if hint in valid:
                actions += ["clone"]
                if carrier == "runtime":
                    actions += ["shared", "loaded", "fresh"]
            for action in actions:
                cases.append({"name": f"subtype_{len(cases)}", "input": {
                    "carrier": carrier, "hint": hint, "action": action}})
    return cases


def validate_corpus(value):
    require(same(value, {"schema": "teaql.cpp.runtime_subtype_corpus.v1",
                        "runtime_commit": COMMIT, "cases": canonical_cases()}),
            "The complete canonical typed-view corpus is required")
    return value["cases"]


def validate_results(value, cases):
    require(type(value) is list and len(value) == len(cases), "Incomplete typed-view observations")
    good_keys = {"ok", "static_type", "runtime_type", "root", "json_type",
                 "mutation_has_type", "changes", "other_view"}
    for result, case in zip(value, cases):
        require(type(result) is dict and type(result.get("ok")) is bool, "Malformed typed observation")
        if not result["ok"]:
            require(set(result) == {"ok", "entity", "message"} and result["entity"] == "School"
                    and result["message"] == "invalid or ambiguous subtype metadata for typed view",
                    "Unsafe or malformed subtype error")
            continue
        require(set(result) == good_keys and result["static_type"] == "School"
                and type(result["runtime_type"]) is str and type(result["root"]) is str
                and (result["json_type"] is None or type(result["json_type"]) is str)
                and type(result["mutation_has_type"]) is bool, "Malformed successful subtype view")
        if case["input"]["carrier"] == "runtime":
            require(type(result["changes"]) is int and result["changes"] >= 0
                    and type(result["other_view"]) is bool, "Malformed runtime observation")
        else:
            require(result["changes"] is None and result["other_view"] is None,
                    "Core view acquired a runtime carrier")
    return value


def validate_expected(value, cases):
    require(type(value) is dict and set(value) == {
        "schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "source_sha256", "observations"},
        "Malformed source-bound typed-view receipt")
    require(value["schema"] == "teaql.cpp.runtime_subtype_observations.v1"
            and value["runtime_commit"] == COMMIT and value["corpus_sha256"] == digest(CORPUS)
            and value["fixture_sha256"] == digest(FIXTURE)
            and same(value["source_sha256"], reference_hashes()), "Typed-view reference provenance differs")
    return validate_results(value["observations"], cases)


def observe(executable, cases, environment=None):
    env = dict(os.environ if environment is None else environment)
    env.update({"TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"})
    with tempfile.TemporaryDirectory(prefix="teaql_runtime_subtype_observer_") as owned:
        completed = subprocess.run([str(Path(executable).resolve())], cwd=owned, env=env,
            input="".join(json.dumps(case["input"]) + "\n" for case in cases),
            text=True, capture_output=True, timeout=30)
    require(completed.returncode == 0 and completed.stderr == "", "Subtype observer failed or emitted diagnostics")
    return validate_results([strict_json(line) for line in completed.stdout.splitlines()], cases)


def compare(actual, expected):
    require(same(actual, expected), "Typed-view observations differ from locked Rust")


def controls(record, cases):
    count = 0

    def rejected(function, *arguments):
        nonlocal count
        try:
            function(*arguments)
        except (ContractError, ValueError):
            count += 1
        else:
            raise ContractError("Corruption was accepted")

    corpus = strict_json(CORPUS.read_text())
    for key in ["schema", "runtime_commit", "cases"]:
        broken = copy.deepcopy(corpus)
        broken[key] = None
        rejected(validate_corpus, broken)
    for key in record:
        broken = copy.deepcopy(record)
        broken[key] = None
        rejected(validate_expected, broken, cases)
    for key, replacement in [("ok", 1), ("changes", True), ("other_view", 0),
                             ("mutation_has_type", 0), ("runtime_type", None), ("extra", 1)]:
        broken = copy.deepcopy(record)
        index = next(i for i, case in enumerate(cases) if case["input"]["carrier"] == "runtime"
                     and broken["observations"][i]["ok"])
        broken["observations"][index][key] = replacement
        rejected(validate_expected, broken, cases)
    broken = copy.deepcopy(record)
    index = next(i for i, result in enumerate(broken["observations"]) if not result["ok"])
    broken["observations"][index]["message"] += " PRIVATE-INVALID-SUBTYPE"
    rejected(validate_expected, broken, cases)
    changed = copy.deepcopy(record["observations"])
    changed[0]["runtime_type"] = "WrongType"
    rejected(compare, changed, record["observations"])
    for text in ['{"x":1,"x":2}', '{"x":NaN}', '{"x":Infinity}']:
        rejected(strict_json, text)
    return count


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=["differential", "controls"], required=True)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    cases = validate_corpus(strict_json(CORPUS.read_text()))
    record = strict_json(args.expected.read_text())
    expected = validate_expected(record, cases)
    if args.mode == "differential":
        compare(observe(args.cpp, cases), expected)
        print(json.dumps({"matched": len(cases), "total": len(cases), "optimized": bool(sys.flags.optimize)}))
    else:
        print(json.dumps({"corruptions_rejected": controls(record, cases), "optimized": bool(sys.flags.optimize)}))


if __name__ == "__main__":
    try:
        main()
    except (ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("Runtime subtype rejected: " + str(error)) from error
