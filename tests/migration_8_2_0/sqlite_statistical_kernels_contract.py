"""Canonical SQLite kernel cases and unconditional evidence validation."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

from stream_capture_decision_contract import ContractError, same, strict_json

ROOT = Path(__file__).resolve().parents[2]
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
CORPUS = ROOT / "tests/parity/sqlite_statistical_kernels_corpus_8_2_0.json"
FIXTURE = ROOT / "tests/parity/sqlite_statistical_kernels_8_2_0_original.rs"
SCHEMA = "teaql.cpp.sqlite_statistical_kernels_observations.v1"
SOURCES = ["teaql-provider-sqlite/src/statistical_functions.rs",
           "teaql-provider-sqlite/src/lib.rs", "Cargo.lock"]


def require(condition, message):
    if not condition:
        raise ContractError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def reference_hashes():
    reference = ROOT / ".reference/teaql_rs_8_2_0"
    return {name: digest(reference / name) for name in SOURCES}


def canonical_cases():
    populations = {
        "empty": "SELECT 1 v WHERE 0",
        "null": "SELECT NULL v",
        "nulls": "SELECT NULL v UNION ALL SELECT NULL",
        "singleton": "SELECT 7 v",
        "zero": "SELECT 0 v UNION ALL SELECT 0",
        "known": "SELECT 800 v UNION ALL SELECT 800 UNION ALL SELECT 800 UNION ALL SELECT 800 UNION ALL SELECT 100 UNION ALL SELECT NULL",
        "large": "SELECT 9007199254740992 v UNION ALL SELECT 9007199254740993",
        "maximum": "SELECT 9223372036854775806 v UNION ALL SELECT 9223372036854775807",
        "minimum": "SELECT -9223372036854775808 v UNION ALL SELECT -9223372036854775807",
        "mixed_forward": "SELECT 9007199254740993 v UNION ALL SELECT 9007199254740992.0",
        "mixed_reverse": "SELECT 9007199254740992.0 v UNION ALL SELECT 9007199254740993",
        "mixed_maximum": "SELECT 9223372036854775807 v UNION ALL SELECT 9223372036854775808.0",
        "signed": "SELECT -1 v UNION ALL SELECT -9223372036854775808 UNION ALL SELECT NULL",
        "wide_integer": "SELECT -9223372036854775808 v UNION ALL SELECT 9223372036854775807",
        "finite_real": "SELECT 0.5 v UNION ALL SELECT 1.5 UNION ALL SELECT -2.5",
        "subnormal": "SELECT 5e-324 v UNION ALL SELECT 1e-323",
        "nan_becomes_null": "SELECT 0.0/0.0 v UNION ALL SELECT 3",
        "overflow": "SELECT -1e308 v UNION ALL SELECT 1e308",
        "infinity": "SELECT 1e999 v",
        "text": "SELECT 'KERNEL_PRIVATE_CANARY' v",
        "numeric_text": "SELECT '2' v",
        "blob": "SELECT x'0100ff' v",
        "late_invalid": "SELECT 1 v UNION ALL SELECT 2 UNION ALL SELECT 'KERNEL_PRIVATE_CANARY'",
    }
    functions = ["var_samp", "var_pop", "stddev", "stddev_samp", "stddev_pop",
                 "bit_and", "bit_or", "bit_xor"]
    cases = [{"name": function + "_" + name,
              "sql": f"SELECT {function}(v) FROM ({population})"}
             for function in functions for name, population in populations.items()]
    grouped = "SELECT 1 g,1 v UNION ALL SELECT 1,3 UNION ALL SELECT 2,8 UNION ALL SELECT 3,NULL"
    for function in functions:
        cases.append({"name": function + "_grouped",
                      "sql": f"SELECT g,{function}(v) FROM ({grouped}) GROUP BY g ORDER BY g"})
    cases += [
        {"name": "independent_states", "sql": "SELECT var_pop(v),var_samp(v),stddev_pop(v),bit_xor(v),var_pop(-v) FROM (SELECT 1 v UNION ALL SELECT 3 UNION ALL SELECT 8)"},
        {"name": "distinct", "sql": "SELECT var_pop(DISTINCT v),bit_xor(DISTINCT v) FROM (SELECT 1 v UNION ALL SELECT 1 UNION ALL SELECT 3)"},
        {"name": "filtered", "sql": "SELECT var_pop(v) FILTER(WHERE v>1),bit_or(v) FILTER(WHERE v<4) FROM (SELECT 1 v UNION ALL SELECT 3 UNION ALL SELECT 8)"},
        {"name": "wrong_arity_zero", "sql": "SELECT var_pop()"},
        {"name": "wrong_arity_two", "sql": "SELECT bit_xor(1,2)"},
        {"name": "unsupported_window", "sql": "SELECT var_pop(1) OVER ()"},
        {"name": "repeated_after_errors", "sql": "SELECT var_pop(v),bit_xor(v) FROM (SELECT 1 v UNION ALL SELECT 3)"},
    ]
    return cases


def validate_corpus(value):
    require(same(value, {"schema": "teaql.cpp.sqlite_statistical_kernels_corpus.v1",
                        "runtime_commit": COMMIT, "cases": canonical_cases()}),
            "The complete canonical SQLite kernel corpus is required")
    return value["cases"]


def validate_observations(value, cases):
    require(type(value) is list and len(value) == len(cases), "Missing SQLite kernel observations")
    for case, item in zip(cases, value):
        require(type(item) is dict and item.get("name") == case["name"], "Misordered kernel observation")
        if set(item) == {"name", "rows"}:
            require(type(item["rows"]) is list, "Kernel rows must be a list")
            for row in item["rows"]:
                require(type(row) is list and row, "A kernel row needs typed values")
                for cell in row:
                    require(type(cell) is dict, "A kernel value must be typed")
                    if cell == {"kind": "null"}:
                        continue
                    if set(cell) == {"kind", "value"} and cell["kind"] == "integer":
                        text = cell["value"]
                        require(type(text) is str and re.fullmatch(r"0|-?[1-9][0-9]*", text)
                                and -(2**63) <= int(text) < 2**63, "Invalid i64 kernel result")
                    elif set(cell) == {"kind", "bits"} and cell["kind"] == "real":
                        bits = cell["bits"]
                        require(type(bits) is str and re.fullmatch(r"0|[1-9a-f][0-9a-f]{0,15}", bits)
                                and (int(bits, 16) >> 52) & 2047 != 2047, "Invalid finite f64 result bits")
                    else:
                        raise ContractError("Unexpected kernel result storage class")
        else:
            require(set(item) == {"name", "code", "error"} and type(item["code"]) is int
                    and item["code"] == 1 and type(item["error"]) is str and item["error"]
                    and "KERNEL_PRIVATE_CANARY" not in item["error"], "Unsafe or malformed kernel error")
    return value


def validate_expected(value, cases):
    require(type(value) is dict and set(value) == {"schema", "runtime_commit", "corpus_sha256",
            "fixture_sha256", "source_sha256", "observations"}, "Malformed original kernel record")
    require(value["schema"] == SCHEMA and value["runtime_commit"] == COMMIT
            and value["corpus_sha256"] == digest(CORPUS) and value["fixture_sha256"] == digest(FIXTURE)
            and same(value["source_sha256"], reference_hashes()), "Original kernel source binding differs")
    return validate_observations(value["observations"], cases)


def observe(executable, cases, env=None):
    require(Path(executable).is_file(), "Compile and successfully link the observer first")
    payload = "".join(json.dumps(case) + "\n" for case in cases)
    with tempfile.TemporaryDirectory(prefix="teaql_sqlite_kernel_observer_") as directory:
        result = subprocess.run([str(Path(executable).resolve())], input=payload, text=True,
                                capture_output=True, cwd=directory, env=env, timeout=120)
        require(result.returncode == 0 and not result.stderr, "The kernel observer failed: " + result.stderr[-1000:])
        require(not list(Path(directory).iterdir()), "The numeric observer created unexpected outputs")
    return validate_observations([strict_json(line) for line in result.stdout.splitlines()], cases)
