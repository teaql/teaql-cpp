#!/usr/bin/env python3
"""Qualify exact immutable dictionary observations and admission controls."""
import argparse
import gzip
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from indexed_symbols_inputs import (ROOT, COMMIT, REFERENCE, CORPUS, SOURCES, SLOTS, INTEGERS,
    ContractError, require, same, strict_json, digest, canonical_corpus, validate_corpus, cpp_fixture)

ORIGINAL_REPORT_SHA256 = "ef257df4e1b44aa0f50d375f47bb0c645971774e929c1752d7ffad24318c0cb2"

def validate_observations(value, corpus):
    require(type(value) is list and len(value) == len(corpus["cases"]), "Every complete dictionary record is required")
    keys = {"case", "input", "name", "validation", "field_access", "relation_access", "field_lookup", "relation_lookup",
            "model_debug", "entity_debug", "integer_debug", "same_layout_self", "same_layout_duplicate",
            "same_layout_foreign", "same_layout_repeated", "equals_self", "equals_duplicate", "id_properties"}
    for record, case in zip(value, corpus["cases"]):
        require(type(record) is dict and set(record) == keys and record["case"] == case["case"], "Exact ordered record shape required")
        require(same(record["input"], {name: case[name] for name in ["entities", "entity", "fields", "relations", "queries"]}),
                "Observer declarations differ from the common model input")
        require(all(type(record[name]) is list and len(record[name]) == len(corpus["slots"])
                    for name in ["field_access", "relation_access"]), "Every boundary slot must be observed")
        require(all(type(record[name]) is list and len(record[name]) == len(case["queries"])
                    for name in ["field_lookup", "relation_lookup"]), "Every named lookup must be observed")
        require(all(type(record[name]) is list and len(record[name]) == 2 and all(type(x) is str for x in record[name])
                    for name in ["model_debug", "entity_debug"]), "Complete compact and pretty Debug strings required")
        require(type(record["integer_debug"]) is list and len(record["integer_debug"]) == len(INTEGERS), "All ID widths must be observed")
        require(all(type(record[name]) is bool for name in ["same_layout_self", "same_layout_duplicate", "same_layout_foreign", "same_layout_repeated", "equals_self", "equals_duplicate"]),
                "Actual layout identity decisions are required")
        require(type(record["id_properties"]) is list and len(record["id_properties"]) == 3,
                "Every distinct ID type must retain copy, ordering and hash behavior")
        require(all(record[name] is None or type(record[name]) is str for name in ["name", "validation"]),
                "Name and static validation errors must retain their actual types")
        require(all(item is None or type(item) is str for name in ["field_access", "relation_access"] for item in record[name]),
                "Slot reads must return strings or absence")
        require(all(item is None or type(item) is int and 0 <= item <= 4294967295
                    for name in ["field_lookup", "relation_lookup"] for item in record[name]), "Lookup slots must remain u32 values")
        require(all(type(row) is list and len(row) == 3 and all(type(pair) is list and len(pair) == 2
                    and all(type(text) is str for text in pair) for pair in row) for row in record["integer_debug"]),
                "Each ID type needs both complete Debug outputs")
        require(all(type(row) is list and len(row) == 4 and all(type(item) is bool for item in row[:3])
                    and type(row[3]) is int for row in record["id_properties"]), "Complete typed ID properties required")
    return value


def validate_original(report, directory, corpus):
    require(type(report) is dict and report.get("schema") == "teaql.cpp.indexed_symbols_original.v1"
            and report.get("status") == "passed" and type(report.get("exit_code")) is int and report["exit_code"] == 0,
            "Original dictionary execution must finish successfully")
    recorded = (directory / "report.json").read_bytes()
    import hashlib
    require(hashlib.sha256(recorded).hexdigest() == ORIGINAL_REPORT_SHA256
            and same(report, strict_json(recorded.decode())), "The complete qualified original receipt must remain unchanged")
    for key in ["build_exit_code", "run_exit_code"]:
        require(type(report.get(key)) is int and report[key] == 0, "Original compilation must precede successful execution")
    require(report.get("runtime_commit") == COMMIT and report.get("corpus_sha256") == digest(CORPUS)
            and same(report.get("source_sha256"), corpus["source_sha256"])
            and report.get("probe_sha256") == digest(ROOT / "tests/parity/indexed_symbols_8_2_0_original.rs")
            and report.get("fixture_producer_sha256") == digest(ROOT / "tests/migration_8_2_0/indexed_symbols_inputs.py")
            and report.get("runner_sha256") == digest(ROOT / "tests/migration_8_2_0/run_indexed_symbols_original.py"),
            "Original source, fixture producer or probe identities differ")
    require(report.get("sources_unchanged") is True and report.get("owned_directory_removed") is True
            and report.get("whole_stage_complete") is False and type(report.get("observed_dictionaries")) is int
            and report["observed_dictionaries"] == len(corpus["cases"]), "The complete original result and cleanup are required")
    owned = Path(report.get("owned_directory", ""))
    require(owned.is_absolute() and owned.parent == Path(tempfile.gettempdir())
            and re.fullmatch("teaql_indexed_symbols_original_[a-zA-Z0-9_]+", owned.name) and not owned.exists(),
            "Original disposable outputs must be removed")
    rustc = report.get("rustc")
    require(type(rustc) is str and Path(rustc).is_absolute() and Path(rustc).name == "rustc"
            and type(report.get("rustc_sha256")) is str and re.fullmatch("[0-9a-f]{64}", report["rustc_sha256"])
            and type(report.get("binary_sha256")) is str and re.fullmatch("[0-9a-f]{64}", report["binary_sha256"]),
            "Original compiler and linked executable identities are required")
    require(report.get("build_command") == [rustc, "--edition=2024", "-C", "opt-level=0", "-C", "debuginfo=0",
            "-C", "debug-assertions=yes", str(owned / "main.rs"), "-o", str(owned / "probe")]
            and report.get("run_command") == [str(owned / "probe")], "Exact original commands must remain bound")
    artifacts = report.get("artifacts")
    wanted = {"build.log", "stderr.log", "stdout.ndjson.gz", "observations.json.gz", "cases.rs.gz", "main.rs.gz"}
    require(type(artifacts) is dict and set(artifacts) == wanted
            and all(digest(directory / name) == checksum for name, checksum in artifacts.items()), "Original artifact identities differ")
    from indexed_symbols_inputs import literal, rust_fixture
    require(gzip.decompress((directory / "cases.rs.gz").read_bytes()).decode() == rust_fixture(corpus),
            "Original observer declarations must match the complete shared input")
    prefix = "#[path=" + literal(str(REFERENCE / "teaql-core/src/symbol.rs"), "rust") + "]\nmod symbol;\n"
    require(gzip.decompress((directory / "main.rs.gz").read_bytes()).decode() == prefix
            + (ROOT / "tests/parity/indexed_symbols_8_2_0_original.rs").read_text(), "The unchanged original module must be the actual implementation")
    raw = [strict_json(line) for line in gzip.decompress((directory / "stdout.ndjson.gz").read_bytes()).decode().splitlines()]
    value = validate_observations(strict_json(gzip.decompress((directory / "observations.json.gz").read_bytes()).decode()), corpus)
    require(same(value, raw), "Parsed and raw original observations must agree exactly")
    return value


def load_original(path, corpus):
    require(path.name == "observations.json.gz", "Use the original source-bound observation artifact")
    directory = path.parent.resolve()
    report = strict_json((directory / "report.json").read_text())
    return validate_original(report, directory, corpus)


def compare_observations(expected, actual, corpus):
    validate_corpus(corpus)
    validate_observations(expected, corpus)
    validate_observations(actual, corpus)
    for i, (before, after) in enumerate(zip(expected, actual)):
        require(same(before, after), f"Exact dictionary observation differs: {i} {corpus['cases'][i]['case']}\noriginal={before}\ncurrent={after}")
    return len(actual)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=["prepare", "compare"], required=True)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--cpp", type=Path)
    parser.add_argument("--expected", type=Path)
    args = parser.parse_args()
    corpus = validate_corpus(strict_json(CORPUS.read_text()))
    if args.mode == "prepare":
        require(args.output is not None, "The fixture destination is required")
        args.output.parent.mkdir(parents=True, exist_ok=True)
        body = cpp_fixture(corpus)
        if not args.output.exists() or args.output.read_text() != body:
            args.output.write_text(body)
        return
    require(args.cpp is not None and args.cpp.is_file() and args.expected is not None and args.expected.is_file(),
            "A linked current observer and original observations are required")
    expected = load_original(args.expected, corpus)
    run = subprocess.run([str(args.cpp.resolve())], capture_output=True, text=True, check=True)
    actual = validate_observations([strict_json(line) for line in run.stdout.splitlines()], corpus)
    compare_observations(expected, actual, corpus)
    print(json.dumps({"matched_complete_dictionaries": len(actual), "optimized": bool(sys.flags.optimize)}))


if __name__ == "__main__":
    main()
