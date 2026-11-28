"""Public joined metadata, SQL, schema, read and ID contracts at Rust 8.2.0."""
import hashlib
import itertools
import json
from pathlib import Path
import subprocess
import tempfile

from stream_capture_decision_contract import ContractError, same, strict_json

ROOT = Path(__file__).resolve().parents[2]
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
CORPUS = ROOT / "tests/parity/joined_inheritance_corpus_8_2_0.json"
FIXTURE = ROOT / "tests/parity/joined_inheritance_8_2_0_original.rs"
SCHEMA = "teaql.cpp.joined_inheritance_observations.v1"
SOURCES = ["teaql-core/src/meta.rs", "teaql-sql/src/inheritance.rs", "teaql-sql/src/dialect.rs",
           "teaql-data-service/src/sql_log.rs", "teaql-runtime/src/context.rs",
           "teaql-provider-sqlite/src/lib.rs", "Cargo.lock"]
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

    def add(mode, **options):
        cases.append({"name": f"{mode}_{len(cases)}", "input": {"mode": mode, **options}})

    for depth, style, columns, hints in itertools.product(range(4), ["declared", "before", "full"],
            ["default", "legacy", "unicode"], [False, True]):
        add("metadata", depth=depth, style=style, columns=columns, hints=hints)
    for depth, root_policy, child_policy in itertools.product(range(4), ["plain", "unknown", "mask"], ["plain", "mask"]):
        add("policies", depth=depth, root_policy=root_policy, child_policy=child_policy)
    for invalid, depth in itertools.product(["repeated_name", "repeated_table", "cross_route", "missing_id",
            "missing_version", "incompatible_type", "incompatible_column", "duplicate_column"], [1, 2]):
        add("physical", depth=depth, invalid=invalid)
    for depth in [0, 1, 2, 63, 64]:
        add("physical", depth=depth, hints=False)
    add("physical", depth=2, conflict=True)
    for depth, columns, form in itertools.product(range(4), ["default", "legacy", "unicode"],
            ["all", "select", "filter", "group", "decimal", "search", "partition", "membership"]):
        add("compile", depth=depth, columns=columns, form=form)
    for depth, columns, leaf_only in itertools.product([1, 2, 3], ["default", "legacy", "unicode"], [False, True]):
        add("ensure", depth=depth, columns=columns, leaf_only=leaf_only)
    for depth, columns in itertools.product([1, 2, 3], ["default", "legacy", "unicode"]):
        add("ensure", depth=depth, columns=columns, legacy=True)
    for invalid in ["missing_id", "missing_version", "cross_route"]:
        add("ensure", depth=1, invalid=invalid)
    for depth, columns, form in itertools.product([1, 2, 3], ["default", "legacy", "unicode"],
            ["all", "parent", "middle", "filter", "group", "decimal", "stream", "early", "membership"]):
        add("read", depth=depth, columns=columns, form=form)
    for depth, leaf_only in itertools.product([1, 2, 3], [False, True]):
        add("ids", depth=depth, leaf_only=leaf_only)
    for columns in ["default", "legacy", "unicode"]:
        for column in ["id", "version", "name", "fee", "campus", "other"]:
            add("columns", depth=2, columns=columns, column=column)
    return cases


def validate_corpus(value):
    require(same(value, {"schema": "teaql.cpp.joined_inheritance_corpus.v1", "runtime_commit": COMMIT,
                        "cases": canonical_cases()}), "The exact complete joined-inheritance corpus is required")
    return value["cases"]


def validate_observations(value, cases):
    require(type(value) is list and len(value) == len(cases), "Missing joined observations")
    for case, item in zip(cases, value):
        require(type(item) is dict and set(item) == {"name", "output"} and item["name"] == case["name"]
                and type(item["output"]) is dict and bool(item["output"]), "Malformed or misordered joined observation")
        require(set(item["output"]) <= {"entities", "leaf", "storage", "sql", "params", "policies", "error",
                "schema", "rows", "autocommit", "chunks", "ids", "spaces", "new"}, "Unknown joined output fields")
        output = item["output"]
        def descriptor(d):
            require(type(d) is dict and set(d) == {"name", "table", "root", "fields", "relations", "children"}, "Invalid descriptor shape")
            require(all(type(d[k]) is str for k in ["name", "table", "root"]), "Invalid descriptor names")
            require(type(d["relations"]) is list and all(type(n) is str for n in d["relations"]), "Invalid relation names")
            require(type(d["fields"]) is list and type(d["children"]) is list, "Invalid descriptor collections")
            for f in d["fields"]:
                require(type(f) is dict and set(f) == {"name", "column", "type", "id", "version", "nullable"}, "Invalid field shape")
                require(all(type(f[k]) is str for k in ["name", "column", "type"]) and all(type(f[k]) is bool for k in ["id", "version", "nullable"]), "Invalid field values")
                require(f["type"] in ["Bool", "I64", "U64", "F64", "Decimal", "Text", "LargeText", "Json", "Date", "Timestamp", "Binary"], "Unknown field carrier")
            for child in d["children"]:
                require(type(child) is dict and set(child) == {"name", "table", "id"} and all(type(n) is str for n in child.values()), "Invalid subtype hints")
        mode = case["input"]["mode"]
        fields = set(output)
        if mode == "metadata":
            require(fields == {"leaf", "storage"}, "Metadata observations require both layouts")
            descriptor(output["leaf"])
            descriptor(output["storage"])
        if mode in ["physical", "columns"]:
            require(fields in [{"entities"}, {"error"}], "Physical admission requires descriptors or an error")
            if "entities" in output:
                require(type(output["entities"]) is list, "Invalid physical descriptors")
                for d in output["entities"]:
                    descriptor(d)
        if mode == "policies":
            require(fields == {"policies"} and type(output["policies"]) is dict
                    and set(output["policies"]) == {"id", "name", "fee", "password", "campus", "specialty", "missing"}, "Incomplete inherited policies")
        if mode == "ensure":
            require(fields in [{"schema", "autocommit"}, {"error", "schema", "autocommit"}], "Schema observations require a complete post-operation snapshot")
        if mode in ["compile", "read"]:
            required = {"sql", "params", "policies"}
            require(fields == {"error"} or required <= fields, "Compiler observations require complete bindings")
            if mode == "compile":
                require(fields in [required, {"error"}], "Compiler observations must not invent execution results")
            elif "error" not in output:
                required |= {"rows"}
                if case["input"].get("form") in ["stream", "early"]:
                    required |= {"chunks"}
                require(fields == required, "Read observations require complete typed execution results")
            if "params" in output:
                require(type(output["params"]) is list and type(output["policies"]) is list
                        and len(output["params"]) == len(output["policies"])
                        and all(type(n) is str for n in output["params"]), "Invalid parameter/provenance values")
        if "policies" in output:
            p = output["policies"]
            require(type(p) in [dict, list] and all(type(n) is str and n in ["Unknown", "Plain", "Masked", "Credential"]
                    for n in (p.values() if type(p) is dict else p)), "Invalid field privacy policy")
        if mode == "ids":
            require(fields == {"ids", "spaces", "new"} and type(output["new"]) is bool and
                    type(output["ids"]) is list and all(type(n) is int and n >= 0 for n in output["ids"]) and
                    type(output["spaces"]) is list and all(type(n) is str for n in output["spaces"]), "Invalid family identity observation")
        for field in ["error", "sql"]:
            if field in output:
                require(type(output[field]) is str and bool(output[field]), "Invalid joined SQL/error")
        if "autocommit" in output:
            require(type(output["autocommit"]) is bool, "Invalid joined transaction state")
        for key in ["rows", "schema"]:
            if key in output:
                require(type(output[key]) is list and all(type(row) is dict and
                        all(type(k) is str and type(v) is str for k, v in row.items()) for row in output[key]), "Invalid joined typed rows")
        if "chunks" in output:
            require(type(output["chunks"]) is list and all(type(n) is int and n >= 0 for n in output["chunks"]), "Invalid joined stream chunks")
    return value


def validate_expected(value, cases):
    require(type(value) is dict and set(value) == {"schema", "runtime_commit", "corpus_sha256", "fixture_sha256",
            "source_sha256", "observations"}, "Malformed original joined record")
    require(value["schema"] == SCHEMA and value["runtime_commit"] == COMMIT and
            value["corpus_sha256"] == digest(CORPUS) and value["fixture_sha256"] == digest(FIXTURE) and
            same(value["source_sha256"], reference_hashes()), "The original joined source binding differs")
    return validate_observations(value["observations"], cases)


def observe(executable, cases, env=None, original=False):
    require(Path(executable).is_file(), "Wait for successful joined observer compilation and linking")
    with tempfile.TemporaryDirectory(prefix="teaql_joined_observer_") as owned:
        result = subprocess.run([str(Path(executable).resolve())],
            input="".join(json.dumps(case) + "\n" for case in cases), text=True, capture_output=True,
            cwd=owned, env=env, timeout=180)
        require(result.returncode == 0 and (not result.stderr or original and result.stderr == SDK_NOTICE),
                "Joined observer execution failed: " + result.stderr[-1800:])
        require(not list(Path(owned).iterdir()), "Joined observer left unexpected owned outputs")
    return validate_observations([strict_json(line) for line in result.stdout.splitlines()], cases)
