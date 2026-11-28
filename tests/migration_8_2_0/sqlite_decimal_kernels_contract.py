"""Canonical exact Decimal inputs and unconditional cross-provider validation."""
import hashlib
import itertools
import json
from pathlib import Path
import re
import subprocess
import tempfile

from stream_capture_decision_contract import ContractError, same, strict_json

ROOT = Path(__file__).resolve().parents[2]
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
CORPUS = ROOT / "tests/parity/sqlite_decimal_kernels_corpus_8_2_0.json"
FIXTURE = ROOT / "tests/parity/sqlite_decimal_kernels_8_2_0_original.rs"
SCHEMA = "teaql.cpp.sqlite_decimal_kernels_observations.v1"
SOURCES = ["teaql-provider-sqlite/src/decimal_functions.rs", "teaql-provider-sqlite/src/lib.rs", "Cargo.lock"]


def require(condition, message):
    if not condition:
        raise ContractError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def reference_hashes():
    return {name: digest(ROOT / ".reference/teaql_rs_8_2_0" / name) for name in SOURCES}


def quoted(text):
    return "'" + text.replace("'", "''") + "'"


def canonical_cases():
    maximum = "79228162514264337593543950335"
    minimum = "-" + maximum
    tiny = "0." + "0" * 27 + "1"
    texts = ["0", "-0", "0.00", "-0.00", "1", "+1", "01", "1.", ".1", "-.1", "1.00",
             "-1.00", "1_000", "1_._0", "1e2", "1E-28", " 1", "1 ", "", ".", "+", "--1",
             "NaN", "Infinity", maximum, minimum, maximum + ".0", maximum + "0", tiny,
             "0." + "0" * 28 + "1", "1." + "0" * 29, "0." + "1" * 28,
             "0." + "1" * 29, "123456789012.3456789", "3.50", "3.5", "12_", "1..2",
             "KERNEL_PRIVATE_CANARY", "中文", "1\u00a0", "1_2.3_4", "1\t", "1\n"]
    cases = []

    def add(name, sql, setup=None):
        cases.append({"name": name, "sql": sql, "setup": setup or []})

    def population(values):
        return " UNION ALL ".join("SELECT " + ("NULL" if value is None else quoted(value)) + (" v" if index == 0 else "")
                                  for index, value in enumerate(values))

    def total(name, values):
        add(name, "SELECT teaql_decimal_sum(v) FROM (" + population(values) + ")")

    for index, text in enumerate(texts):
        add("valid_" + str(index), "SELECT teaql_decimal_valid(" + quoted(text) + ")")
        total("singleton_" + str(index), [text])
    for index, literal in enumerate(["NULL", "1", "1.5", "x'3132'", "x''", "CAST(x'ff' AS TEXT)",
                                      "CAST(x'31c2' AS TEXT)", "CAST(x'31e228' AS TEXT)",
                                      "CAST(x'310032' AS TEXT)"]):
        add("storage_valid_" + str(index), "SELECT teaql_decimal_valid(" + literal + ")")
        add("storage_sum_" + str(index), "SELECT teaql_decimal_sum(" + literal + ")")
    for name, values in {
        "empty": None, "all_null": [None, None], "known": ["3.50", "2", "10", "123456789012.3456789", "-0.1"],
        "overflow_positive": [maximum, "1"], "overflow_negative": [minimum, "-1"],
        "fractional_positive": [maximum, "0.1"], "fractional_negative": [minimum, "-0.1"],
        "exact_trim": ["792281625142643375935439503.35"] * 2,
        "negative_fraction": ["-0.05", "0.01"], "zero_scale": [maximum, minimum, "0.0000"],
        "zero_tiny_scale": [maximum, tiny, minimum, "-" + tiny],
        "growing_intermediate": [maximum, tiny, maximum, minimum, minimum],
        "late_invalid": [maximum, tiny, "KERNEL_PRIVATE_CANARY"],
    }.items():
        if values is None:
            add(name, "SELECT teaql_decimal_sum(v) FROM (SELECT '1' v WHERE 0)")
        else:
            total(name, values)
    for group, values in enumerate([[maximum, "1", minimum], [maximum, "0.1", minimum],
                                     [maximum, tiny, minimum], [minimum, "-1", maximum],
                                     [maximum, maximum, minimum, minimum, tiny]]):
        for index, order in enumerate(sorted(set(itertools.permutations(values)))):
            total(f"permutation_{group}_{index}", order)
    pairs = [(left, right) for left in ["-10", "0", "1", "1.00", maximum, "bad", "中文"]
             for right in ["-2", "0.00", "1.0", "10", maximum, "z"]]
    for index, (left, right) in enumerate(pairs):
        lhs = "(" + quoted(left) + " COLLATE TEAQL_DECIMAL)"
        rhs = quoted(right)
        add("compare_" + str(index), f"SELECT {lhs}<{rhs}, {lhs}={rhs}, {lhs}>{rhs}")
    add("grouped", "SELECT g,teaql_decimal_sum(v) FROM (SELECT 1 g,'1.20' v UNION ALL SELECT 1,'2.3' UNION ALL SELECT 2,NULL UNION ALL SELECT 3,'-0.1') GROUP BY g ORDER BY g")
    add("collated_groups", "SELECT count(*) FROM (SELECT '1.0' v UNION ALL SELECT '1.00' UNION ALL SELECT '2') GROUP BY v COLLATE TEAQL_DECIMAL ORDER BY v COLLATE TEAQL_DECIMAL")
    add("distinct", "SELECT teaql_decimal_sum(DISTINCT v) FROM (SELECT '1.20' v UNION ALL SELECT '1.20' UNION ALL SELECT '2.3')")
    add("filtered", "SELECT teaql_decimal_sum(v) FILTER(WHERE k=1) FROM (SELECT 1 k,'1.00' v UNION ALL SELECT 2,'KERNEL_PRIVATE_CANARY')")
    add("independent", "SELECT teaql_decimal_sum(v),teaql_decimal_sum(v) FROM (SELECT '1.20' v UNION ALL SELECT '2.3')")
    add("many_rows", "WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i+1 FROM n WHERE i<10000) SELECT teaql_decimal_sum('0.0000000000000000000000000001') FROM n")
    schema = "CREATE TABLE amounts(id INTEGER PRIMARY KEY, value DECIMAL_TEXT COLLATE TEAQL_DECIMAL CHECK(value IS NULL OR teaql_decimal_valid(value)))"
    inserts = "INSERT INTO amounts(value) VALUES('3.50'),('2'),('10'),('123456789012.3456789'),('-0.1'),(NULL)"
    add("schema_order", "SELECT typeof(value),value FROM amounts ORDER BY value,id", [schema, inserts])
    add("schema_equal", "SELECT value FROM amounts WHERE value='3.5'", [schema, inserts])
    add("schema_sum", "SELECT teaql_decimal_sum(value),typeof(sum(value)) FROM amounts", [schema, inserts])
    for index, value in enumerate(["+1", "01", "1.", "KERNEL_PRIVATE_CANARY", "1", "1.20"]):
        add("schema_check_" + str(index), "SELECT value FROM amounts", [schema, "INSERT INTO amounts(value) VALUES(" + quoted(value) + ")"])
    add("numeric_affinity_rejected", "SELECT teaql_decimal_sum(value) FROM amounts", ["CREATE TABLE amounts(value NUMERIC)", "INSERT INTO amounts VALUES('123456789012.3456789')"])
    add("wrong_arity", "SELECT teaql_decimal_sum(1,2)")
    add("unsupported_window", "SELECT teaql_decimal_sum('1') OVER ()")
    return cases


def validate_corpus(value):
    require(same(value, {"schema": "teaql.cpp.sqlite_decimal_kernels_corpus.v1", "runtime_commit": COMMIT,
                        "cases": canonical_cases()}), "The complete exact Decimal corpus is required")
    return value["cases"]


def validate_observations(values, cases):
    require(type(values) is list and len(values) == len(cases), "Missing exact Decimal observations")
    for case, item in zip(cases, values):
        require(type(item) is dict and item.get("name") == case["name"], "Misordered exact Decimal observation")
        if set(item) == {"name", "rows"}:
            require(type(item["rows"]) is list, "Decimal rows must be a list")
            for row in item["rows"]:
                require(type(row) is list and row, "Decimal rows require typed values")
                for cell in row:
                    require(type(cell) is dict, "A Decimal result must be typed")
                    if cell == {"kind": "null"}:
                        continue
                    if set(cell) == {"kind", "value"} and cell["kind"] == "integer":
                        text = cell["value"]
                        require(type(text) is str and re.fullmatch(r"0|-?[1-9][0-9]*", text)
                                and -(2**63) <= int(text) < 2**63, "Invalid integer result")
                    elif set(cell) == {"kind", "value"} and cell["kind"] == "text":
                        require(type(cell["value"]) is str and "KERNEL_PRIVATE_CANARY" not in cell["value"], "Unsafe TEXT result")
                    else:
                        raise ContractError("Unexpected exact Decimal result storage")
        else:
            require(set(item) == {"name", "code", "error"} and type(item["code"]) is int
                    and item["code"] in [1, 19] and type(item["error"]) is str and item["error"]
                    and "KERNEL_PRIVATE_CANARY" not in item["error"], "Unsafe or malformed Decimal error")
    return values


def validate_expected(value, cases):
    require(type(value) is dict and set(value) == {"schema", "runtime_commit", "corpus_sha256",
            "fixture_sha256", "source_sha256", "observations"}, "Malformed exact Decimal record")
    require(value["schema"] == SCHEMA and value["runtime_commit"] == COMMIT
            and value["corpus_sha256"] == digest(CORPUS) and value["fixture_sha256"] == digest(FIXTURE)
            and same(value["source_sha256"], reference_hashes()), "Exact Decimal source binding differs")
    return validate_observations(value["observations"], cases)


def observe(executable, cases, env=None):
    require(Path(executable).is_file(), "Compile and successfully link the observer first")
    with tempfile.TemporaryDirectory(prefix="teaql_sqlite_decimal_observer_") as directory:
        result = subprocess.run([str(Path(executable).resolve())], input="".join(json.dumps(c) + "\n" for c in cases),
            text=True, capture_output=True, env=env, cwd=directory, timeout=120)
        require(result.returncode == 0 and not result.stderr, "The Decimal observer failed: " + result.stderr[-1000:])
        require(not list(Path(directory).iterdir()), "The Decimal observer created unexpected outputs")
    return validate_observations([strict_json(line) for line in result.stdout.splitlines()], cases)
