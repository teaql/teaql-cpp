"""Public Decimal SQL/schema/typed-row observations at the exact 8.2.0 source."""
import hashlib
import itertools
import json
from pathlib import Path
import subprocess
import tempfile

from stream_capture_decision_contract import ContractError, same, strict_json

ROOT = Path(__file__).resolve().parents[2]
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
CORPUS = ROOT / "tests/parity/sqlite_decimal_integration_corpus_8_2_0.json"
FIXTURE = ROOT / "tests/parity/sqlite_decimal_integration_8_2_0_original.rs"
SCHEMA = "teaql.cpp.sqlite_decimal_integration_observations.v1"
SOURCES = ["teaql-provider-sqlite/src/lib.rs", "teaql-sql/src/dialect.rs",
           "teaql-sql/src/statistical.rs", "teaql-sql/src/executor.rs",
           "teaql-runtime/src/context.rs", "teaql-runtime/src/telemetry_startup.rs", "Cargo.lock"]
SDK_NOTICE = "TeaQL telemetry: supported, disabled. Enable full masked diagnostics with TEAQL_TELEMETRY_ENABLED=true TEAQL_TELEMETRY_SERVICE_NAME=<application-name> TEAQL_TELEMETRY_OTLP_ENDPOINT=<collector-url>\n"


def require(condition, message):
    if not condition:
        raise ContractError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def reference_hashes():
    return {name: digest(ROOT / ".reference/teaql_rs_8_2_0" / name) for name in SOURCES}


def canonical_cases():
    cases = []
    col = lambda name: {"kind": "column", "value": name}
    literal = lambda kind, value: {"kind": kind, "value": value}
    function = lambda name, *args: {"kind": "function", "function": name, "args": list(args)}
    binary = lambda op, a, b: {"kind": "binary", "op": op, "args": [a, b]}

    def add(name, mode, **options):
        cases.append({"name": name, "input": {"mode": mode, **options}})

    literals = [literal("decimal", "3.50"), literal("i64", "3"), literal("u64", "4"),
                literal("text", "3.50"), literal("text", "bad"), literal("f64", "3.5"),
                literal("bool", True), {"kind": "null"}, {"kind": "typed_null", "value": "Decimal"}]
    for op, index, reverse, mask in itertools.product(["Eq", "Ne", "Gt", "Gte", "Lt", "Lte", "Like"], range(len(literals)), [False, True], [False, True]):
        a, b = col("amount"), literals[index]
        if reverse:
            a, b = b, a
        add(f"compare_{op}_{index}_{int(reverse)}_{int(mask)}", "expression", expr=binary(op, a, b), mask=mask)
    for index, operand in enumerate([col("amount"), col("other"), col("real"), col("text"),
                                    function("Sum", col("amount")), function("Identity", col("amount"))]):
        for function_name in ["Count", "CountDistinct", "Sum", "Avg", "Min", "Max", "Stddev", "StddevPop", "VarSamp", "VarPop", "BitAnd", "BitOr", "BitXor"]:
            add(f"function_{function_name}_{index}", "expression", expr=function(function_name, operand))
    for field_type, function_name in itertools.product(["Decimal", "I64", "U64", "F64", "Bool", "Text"],
            ["Count", "CountDistinct", "Sum", "Avg", "Min", "Max", "Stddev", "StddevPop", "VarSamp", "VarPop", "BitAnd", "BitOr", "BitXor"]):
        add(f"aggregate_{field_type}_{function_name}", "aggregate", type=field_type, function=function_name)
    for op, values in itertools.product(["In", "NotIn", "InLarge", "NotInLarge"],
            [[], [literals[0], literals[1]], [literals[3], literals[0]], [literals[0], literals[5]], [literals[0], literals[6]]]):
        add(f"in_{op}_{len(cases)}", "expression", expr=binary(op, col("amount"), {"kind": "list", "value": values}), mask=True)
    for index, bounds in enumerate([(literals[0], literals[1]), (literals[3], literals[5]), (literals[5], literals[0])]):
        add("between_"+str(index), "expression", expr={"kind": "between", "args": [col("amount"), *bounds]})
    for index, expr in enumerate([col("amount"), col("other"), function("Sum", col("amount")), function("Count", col("amount"))]):
        for direction in ["Asc", "Desc"]:
            add(f"order_{index}_{direction}", "order", expr=expr, direction=direction)
    for index, (operand, value) in enumerate([
            (col("other"), literal("i64", "3")), (col("real"), literal("f64", "3.5")),
            (col("text"), literal("text", "3.50")), (col("flag"), literal("bool", True)),
            (function("Count", col("amount")), literal("i64", "1")),
            (function("Sum", col("other")), literal("i64", "3"))]):
        for op, reverse in itertools.product(["Eq", "Gt", "Like"], [False, True]):
            a, b = (value, operand) if reverse else (operand, value)
            add(f"ordinary_{index}_{op}_{int(reverse)}", "expression", expr=binary(op, a, b), mask=True)
    for column, p, s in itertools.product(["amount", "Legacy Amount", 'amount"quote', "金额"], [None, 19], [None, 7]):
        for mode in ["schema_type", "column", "create"]:
            add(f"{mode}_{len(cases)}", mode, column=column, precision=p, scale=s)
    for function_name in ["Sum", "Avg", "Identity"]:
        add("arity_"+function_name, "expression", expr=function(function_name))
    valid = "DECIMAL_TEXT(19,7) COLLATE TEAQL_DECIMAL CHECK(amount IS NULL OR teaql_decimal_valid(amount))"
    for index, declaration in enumerate([
        valid, "NUMERIC(19,7)", "DECIMAL(19,7)", "TEXT COLLATE TEAQL_DECIMAL",
        "DECIMAL_TEXT(19,7)", "DECIMAL_TEXT(19,7) COLLATE TEAQL_DECIMAL",
        valid.replace("CHECK", "/* CHECK") + " */",
        "DECIMAL_TEXT(19,7) COLLATE TEAQL_DECIMAL DEFAULT 'CHECK(amount IS NULL OR teaql_decimal_valid(amount))'",
        "DECIMAL_TEXT(19,7) COLLATE TEAQL_DECIMAL CHECK((amount IS NULL OR teaql_decimal_valid(amount)) OR 1)",
        "DECIMAL_TEXT(19,7) COLLATE TEAQL_DECIMAL CHECK((amount IS NULL OR teaql_decimal_valid(amount)))",
        "DECIMAL_TEXT(19,7) COLLATE TEAQL_DECIMAL CHECK(amount IS NULL OR teaql_decimal_valid(other))",
        "DECIMAL_TEXT(19,7) COLLATE TEAQL_DECIMAL CHECK(1) /* CHECK(amount IS NULL OR teaql_decimal_valid(amount)) */",
        valid.replace("19,7", "18,2"), valid.replace("19,7", "38,10"),
    ]):
        add("ensure_existing_"+str(index), "ensure", setup=["CREATE TABLE amounts(id INTEGER PRIMARY KEY NOT NULL, amount " + declaration + ", other INTEGER)"], repeat=True)
    add("ensure_new", "ensure", repeat=True)
    add("ensure_add", "ensure", setup=["CREATE TABLE amounts(id INTEGER PRIMARY KEY NOT NULL)"], repeat=True)
    for declaration, literal_value in itertools.product(["DECIMAL_TEXT", "NUMERIC", "DECIMAL"], ["'3.50'", "'123456789012.3456789'", "'bad'", "NULL"]):
        add("raw_"+str(len(cases)), "raw", setup=[f"CREATE TABLE raw_amount(value {declaration})", f"INSERT INTO raw_amount VALUES({literal_value})"], sql="SELECT value FROM raw_amount")
    for column in ["amount", "Legacy Amount", "金额"]:
        for form in ["list", "group", "expression", "having", "order", "filter", "in", "stream", "early", "layered"]:
            add(f"execute_{form}_{len(cases)}", "execute", column=column, form=form)
    return cases


def validate_corpus(value):
    require(same(value, {"schema": "teaql.cpp.sqlite_decimal_integration_corpus.v1", "runtime_commit": COMMIT,
                        "cases": canonical_cases()}), "The complete public Decimal integration corpus is required")
    return value["cases"]


def validate_observations(value, cases):
    require(type(value) is list and len(value) == len(cases), "Missing integration observations")
    for case, item in zip(cases, value):
        require(type(item) is dict and set(item) == {"name", "output"} and item["name"] == case["name"]
                and type(item["output"]) is dict, "Malformed or misordered integration observation")
        output = item["output"]
        require(set(output) <= {"sql", "params", "policies", "rows", "error", "schema", "autocommit", "chunks"}
                and bool(output), "Unknown integration output fields")
        mode = case["input"]["mode"]
        fields = set(output)
        if mode in ["expression", "aggregate", "order"]:
            require(fields in [{"sql", "params", "policies"}, {"error", "params", "policies"}],
                    "Compiler observations require SQL or an error and complete bindings")
            require(type(output["params"]) is list and type(output["policies"]) is list
                    and len(output["params"]) == len(output["policies"]), "Binding policy count differs")
            require(all(type(policy) is str and policy in ["Unknown", "Plain", "Masked", "Credential"] for policy in output["policies"]),
                    "Unknown binding policy")
        elif mode in ["schema_type", "column", "create"]:
            require(fields in [{"sql"}, {"error"}], "Schema compiler observations require SQL or validation failure")
        elif mode == "ensure":
            require(fields in [{"schema", "autocommit"}, {"error", "schema", "autocommit"}],
                    "Schema admission requires its post-operation state")
        elif mode == "raw":
            require(fields in [{"rows"}, {"error"}], "Raw observations require typed rows or an error")
        elif mode == "execute":
            streaming = case["input"]["form"] in ["stream", "early"]
            if streaming:
                require(fields in [{"sql", "rows", "chunks"}, {"sql", "rows", "chunks", "error"}, {"error"}],
                        "Stream observations require SQL, typed rows and chunk boundaries")
            elif case["input"]["form"] == "layered":
                require(fields in [{"rows"}, {"error"}], "Layered observations require runtime results")
            else:
                require(fields in [{"sql", "rows"}, {"sql", "error"}, {"error"}],
                        "Query observations require SQL and typed rows or an error")
        for field in ["sql", "error"]:
            if field in output:
                require(type(output[field]) is str and bool(output[field]), "Malformed SQL/error output")
        for field in ["params", "policies"]:
            if field in output:
                require(type(output[field]) is list and all(type(v) is str for v in output[field]), "Invalid binding output")
        if "rows" in output:
            require(type(output["rows"]) is list and all(type(row) is dict and all(type(k) is str and type(v) is str for k, v in row.items()) for row in output["rows"]), "Invalid typed result rows")
        if "schema" in output:
            require(type(output["schema"]) is list and all(type(v) is str for v in output["schema"]), "Invalid schema snapshot")
        if "autocommit" in output:
            require(type(output["autocommit"]) is bool, "Invalid transaction snapshot")
        if "chunks" in output:
            require(type(output["chunks"]) is list and all(type(v) is int and v >= 0 for v in output["chunks"]), "Invalid stream snapshot")
    return value


def validate_expected(value, cases):
    require(type(value) is dict and set(value) == {"schema", "runtime_commit", "corpus_sha256", "fixture_sha256", "source_sha256", "observations"}, "Malformed original integration record")
    require(value["schema"] == SCHEMA and value["runtime_commit"] == COMMIT and value["corpus_sha256"] == digest(CORPUS)
            and value["fixture_sha256"] == digest(FIXTURE) and same(value["source_sha256"], reference_hashes()), "Original integration source binding differs")
    return validate_observations(value["observations"], cases)


def observe(executable, cases, env=None, original=False):
    require(Path(executable).is_file(), "Compile and successfully link the integration observer first")
    with tempfile.TemporaryDirectory(prefix="teaql_decimal_integration_observer_") as directory:
        result = subprocess.run([str(Path(executable).resolve())], input="".join(json.dumps(case) + "\n" for case in cases),
            text=True, capture_output=True, env=env, cwd=directory, timeout=180)
        require(result.returncode == 0 and (not result.stderr or original and result.stderr == SDK_NOTICE),
                "The integration observer failed: " + result.stderr[-1400:])
        require(not list(Path(directory).iterdir()), "The integration observer created unexpected outputs")
    return validate_observations([strict_json(line) for line in result.stdout.splitlines()], cases)
