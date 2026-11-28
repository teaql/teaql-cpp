#!/usr/bin/env python3
"""Qualify literal lifetime construction and distinct generated-symbol ID domains."""
import argparse
import copy
import gzip
import importlib.util
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from indexed_symbols_inputs import ROOT, ContractError, require, digest

BASE = '''#include <teaql/core/symbol.hpp>
#include <type_traits>
using namespace teaql;
struct Generation;
struct Definition;
constexpr auto& model = ModelSymbols::literal<Generation, "School">();
constexpr auto& symbols = EntitySymbols::literal<Definition, model, EntityTypeId{0}, SymbolNames<"id", "name">>();
'''
POSITIVES = {
    "literal_and_hash": '''static_assert(symbols.name() == "School");
static_assert(symbols.slot("name") == FieldSlot{1});
static_assert(!std::is_convertible_v<FieldSlot, RelationSlot>);
std::size_t hash_value() { return std::hash<FieldSlot>{}(FieldSlot{1}); }
''',
    "local_constant_copied_into_static_storage": '''const EntitySymbols& local_constant() {
    constexpr char name[] = "id";
    struct LocalDefinition;
    return EntitySymbols::literal<LocalDefinition, model, EntityTypeId{0}, SymbolNames<name>>();
}
''',
}
NEGATIVES = {
    "different_slot_domains": "RelationSlot bad = FieldSlot{0};",
    "implicit_integer": "FieldSlot bad = 1u;",
    "default_model": "ModelSymbols bad;",
    "default_id": "EntityTypeId bad;",
    "private_model_storage": "ModelSymbols bad(std::span<const std::string_view>{});",
    "copy_model": "ModelSymbols bad = model;",
    "copy_entity": "EntitySymbols bad = symbols;",
    "private_entity_storage": "EntitySymbols bad(model, EntityTypeId{0}, {}, {});",
    "runtime_array": 'void bad() { char name[] = "id"; using Names = SymbolNames<name>; }',
    "runtime_view": 'void bad() { std::string_view name = "id"; using Names = SymbolNames<name>; }',
    "unowned_name_list": "struct Names {}; auto& bad = EntitySymbols::literal<Definition, model, EntityTypeId{0}, Names>();",
}


def validate_result(record, accepted):
    require(type(record) is dict and type(record.get("exit_code")) is int
            and type(record.get("stderr")) is str and type(accepted) is bool,
            "Actual compiler status and diagnostics are required")
    if accepted:
        require(record["exit_code"] == 0, "The compiler positive must succeed before negative qualification")
    else:
        require(record["exit_code"] != 0 and re.search(
            r"error:.*(?:deleted|private|no viable|no matching|constraints not satisfied|constant expression|deduction)",
            record["stderr"]), "A compiler failure must reject the intended API boundary")


def rejects(callback):
    try:
        callback()
    except (ContractError, OSError, ValueError, TypeError, KeyError):
        return
    raise ContractError("Invalid compiler qualification was admitted")


def controls():
    spec = importlib.util.spec_from_file_location("indexed_symbols_compiler_imported", Path(__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    invalid = [(None, False), ({}, True), ({"exit_code": False, "stderr": ""}, True),
               ({"exit_code": 0, "stderr": ""}, False), ({"exit_code": 1, "stderr": ""}, True),
               ({"exit_code": 1, "stderr": "fatal error: missing standard header"}, False),
               ({"exit_code": 1, "stderr": "error: unknown identifier"}, False)]
    for module in [sys.modules[__name__], imported]:
        module.validate_result({"exit_code": 0, "stderr": ""}, True)
        module.validate_result({"exit_code": 1, "stderr": "error: call to deleted constructor"}, False)
        for record, accepted in invalid:
            rejects(lambda: module.validate_result(record, accepted))
    return len(invalid)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, required=True)
    parser.add_argument("--record", type=Path)
    args = parser.parse_args()
    lock = json.loads((ROOT / "toolchains.lock.json").read_text())
    llvm = next(row for row in lock["tools"] if row["tool"] == "llvm")
    compiler = (ROOT / ".tools/toolchains" / llvm["directory"] / "bin/clang++").resolve()
    require(args.compiler.resolve() == compiler and compiler.is_file(), "Configure the exact locked local compiler")
    require(args.record is None or not args.record.exists(), "Completed compiler records are immutable")
    version = subprocess.check_output([str(compiler), "--version"], text=True)
    require("clang version " + llvm["version"] in version, "The locked compiler version differs")
    gcc = next(row for row in lock["tools"] if row["tool"] == "gcc")
    flags = ["--gcc-install-dir=" + str(ROOT / ".tools/toolchains" / gcc["directory"] / "lib/gcc/x86_64-conda-linux-gnu" / gcc["version"]),
             "-std=c++20", "-I", str(ROOT / "teaql_core/include"), "-I", str(ROOT / "teaql_memory/include"),
             "-I", str(ROOT / "teaql_async/include"), "-fsyntax-only"]
    records = []
    with tempfile.TemporaryDirectory(prefix="teaql_indexed_symbols_compiler_") as temporary:
        owned = Path(temporary)
        for accepted, cases in [(True, POSITIVES), (False, NEGATIVES)]:
            for label, body in cases.items():
                source = BASE + body + "\n"
                path = owned / (label + ".cpp")
                path.write_text(source)
                command = [str(compiler), *flags, str(path)]
                result = subprocess.run(command, capture_output=True, text=True)
                record = {"case": label, "accepted": accepted, "source": source, "command": command,
                          "exit_code": result.returncode, "stdout": result.stdout, "stderr": result.stderr}
                records.append(record)
                validate_result(record, accepted)
        guard_count = controls()
    require(not owned.exists(), "Owned compiler probes remain")
    report = {"schema": "teaql.cpp.indexed_symbols_compiler.v1", "optimized": bool(sys.flags.optimize),
              "compiler_sha256": digest(compiler), "compiler_version": version, "runner_sha256": digest(Path(__file__)),
              "toolchains_lock_sha256": digest(ROOT / "toolchains.lock.json"), "records": records,
              "owned_directory": str(owned), "owned_directory_removed": True,
              "imported_guard_corruptions_rejected": guard_count}
    if args.record is not None:
        args.record.parent.mkdir(parents=True, exist_ok=True)
        body = (json.dumps(report, indent=2) + "\n").encode()
        args.record.write_bytes(gzip.compress(body, mtime=0) if args.record.suffix == ".gz" else body)
    print(json.dumps({"positive": len(POSITIVES), "negative": len(NEGATIVES),
                      "imported_guard_corruptions_rejected": guard_count,
                      "owned_directory_removed": True, "optimized": bool(sys.flags.optimize)}))


if __name__ == "__main__":
    main()
