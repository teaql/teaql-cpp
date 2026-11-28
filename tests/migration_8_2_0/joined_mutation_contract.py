"""Locked, public SQL-executor observations for joined mutations at Rust 8.2.0."""
import hashlib
import itertools
import json
from pathlib import Path
import subprocess
import tempfile

from stream_capture_decision_contract import ContractError, same, strict_json
from joined_inheritance_contract import SDK_NOTICE

ROOT = Path(__file__).resolve().parents[2]
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
CORPUS = ROOT / "tests/parity/joined_mutation_corpus_8_2_0.json"
BASIS = ROOT / "tests/parity/joined_inheritance_8_2_0_original.rs"
FIXTURE = ROOT / "tests/parity/joined_mutation_8_2_0_original.rs"
SCHEMA = "teaql.cpp.joined_mutation_observations.v1"
SOURCES = ["teaql-core/src/meta.rs", "teaql-core/src/mutation.rs",
           "teaql-data-service/src/lib.rs", "teaql-data-service/src/sql_log.rs",
           "teaql-sql/src/inheritance.rs", "teaql-sql/src/mutation_execution.rs",
           "teaql-sql/src/executor.rs", "teaql-sql/src/dialect.rs",
           "teaql-provider-sqlite/src/lib.rs", "teaql-provider-sqlite/src/inheritance_tests.rs",
           "Cargo.lock"]


def require(condition, message):
    if not condition:
        raise ContractError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def reference_hashes():
    return {name: digest(ROOT / ".reference/teaql_rs_8_2_0" / name) for name in SOURCES}


def fixture_source():
    basis = BASIS.read_text()
    require(basis.count("\nfn main() {") == 1, "The shared read fixture entry point differs")
    return basis.replace("\nfn main() {", "\nfn retained_read_fixture_main() {", 1) + "\n" + FIXTURE.read_text()


def fixture_digest():
    return hashlib.sha256(fixture_source().encode()).hexdigest()


def canonical_cases():
    cases = []

    def add(depth, columns, form, **options):
        cases.append({"name": f"joined_mutation_{len(cases)}", "input": {
            "depth": depth, "columns": columns, "form": form,
            "leaf_only": columns == "legacy", **options}})

    forms = ["insert", "update_root", "update_middle", "update_leaf", "update_mixed",
             "decimal_update", "delete_soft", "delete_hard", "recover", "guard_deny",
             "guard_allow", "guard_changed", "guard_hard_deny", "guard_hard_allow",
             "guard_recover", "stale_update", "stale_delete", "missing_version",
             "missing_row", "missing_child", "duplicate_insert", "rollback_insert",
             "retry_update", "unowned", "unowned_guard", "unowned_batch",
             "recover_id", "recover_version", "recover_unknown"]
    for depth, columns, form in itertools.product([1, 2, 3], ["default", "legacy", "unicode"], forms):
        add(depth, columns, form)
    for depth, form, policies in itertools.product([1, 2, 3], ["update_mixed", "recover", "guard_allow"],
            [("mask", "plain"), ("plain", "mask"), ("unknown", "plain"),
             ("plain", "unknown"), ("mask", "unknown")]):
        add(depth, "legacy", form, root_policy=policies[0], child_policy=policies[1])
    return cases


def validate_corpus(value):
    require(same(value, {"schema": "teaql.cpp.joined_mutation_corpus.v1", "runtime_commit": COMMIT,
                        "cases": canonical_cases()}), "The complete canonical joined-mutation corpus is required")
    return value["cases"]


def validate_observations(value, cases):
    def integer(v):
        return type(v) is int and v >= 0

    def record(v):
        require(type(v) is dict and all(type(k) is str and type(x) is str for k, x in v.items()),
                "Invalid typed mutation record")

    def state(v, config):
        names = ["School", "Academy", "TrainingAcademy", "Layer3"][:config["depth"] + 1]
        require(type(v) is dict and set(v) == set(names), "A complete physical-table snapshot is required")
        for name, rows in v.items():
            require(type(name) is str and type(rows) is list, "Invalid physical-table rows")
            for row in rows:
                record(row)

    def metadata(v, depth=0):
        keys = {"operation", "sql", "params", "policies", "affected", "count", "trace", "comment",
                "outcome", "secrets", "forced_secrets", "statements"}
        require(depth < 16 and type(v) is dict and set(v) == keys, "Invalid physical diagnostic shape")
        require(v["operation"] in ["Query", "Insert", "Update", "Delete", "Recover", "Batch", "Schema"], "Invalid operation")
        for key in ["sql", "comment"]:
            require(v[key] is None or type(v[key]) is str, "Invalid optional diagnostic text")
        for key in ["affected", "count"]:
            require(v[key] is None or integer(v[key]), "Invalid physical result count")
        require(v["outcome"] in [None, "success", "failure", "cancelled"], "Invalid physical outcome")
        for key in ["params", "policies", "secrets", "forced_secrets"]:
            require(type(v[key]) is list and all(type(x) is str for x in v[key]), "Invalid diagnostic values")
        require(len(v["params"]) == len(v["policies"]) or v["operation"] == "Batch", "Missing binding policies")
        require(all(x in ["Unknown", "Plain", "Masked", "Credential"] for x in v["policies"]), "Invalid binding policy")
        require(type(v["trace"]) is list, "Invalid typed trace")
        for trace in v["trace"]:
            require(type(trace) is dict and set(trace) == {"kind", "entity", "id", "comment"}, "Invalid trace node")
            require(trace["kind"] in ["Operation", "Request", "Relation", "Entity", "Provider", "Sql", "Comment", "Purpose", "AuditReason"]
                    and type(trace["entity"]) is str and type(trace["comment"]) is str
                    and (trace["id"] is None or integer(trace["id"])), "Invalid typed trace values")
        require(type(v["statements"]) is list, "Missing diagnostic children")
        for child in v["statements"]:
            metadata(child, depth + 1)

    require(type(value) is list and len(value) == len(cases), "Missing joined mutation observations")
    for case, item in zip(cases, value):
        require(type(item) is dict and set(item) == {"name", "output"} and item["name"] == case["name"], "Misordered mutation observation")
        output = item["output"]
        require(type(output) is dict and set(output) == {"before", "attempts", "autocommit"}
                and type(output["autocommit"]) is bool, "Incomplete transaction observation")
        state(output["before"], case["input"])
        require(type(output["attempts"]) is list and len(output["attempts"]) == (2 if case["input"]["form"] == "retry_update" else 1),
                "Missing mutation attempts")
        for attempt in output["attempts"]:
            require(type(attempt) is dict and set(attempt) == {"result", "events", "committed", "after"}
                    and type(attempt["committed"]) is bool, "Incomplete mutation attempt")
            state(attempt["after"], case["input"])
            result = attempt["result"]
            require(type(result) is dict and (set(result) == {"error"} or
                    set(result) == {"affected", "generated", "snapshot", "metadata"}), "Invalid mutation result")
            if "error" in result:
                require(type(result["error"]) is str and bool(result["error"]), "Invalid mutation error")
            else:
                require(integer(result["affected"]), "Invalid logical mutation count")
                record(result["generated"])
                if result["snapshot"] is not None:
                    record(result["snapshot"])
                metadata(result["metadata"])
            require(type(attempt["events"]) is list, "Missing actual execution observations")
            for event in attempt["events"]:
                metadata(event)
    return value


def validate_expected(value, cases):
    require(type(value) is dict and set(value) == {"schema", "runtime_commit", "corpus_sha256",
            "fixture_sha256", "basis_sha256", "extension_sha256", "source_sha256", "observations"},
            "Malformed original joined-mutation record")
    require(value["schema"] == SCHEMA and value["runtime_commit"] == COMMIT and
            value["corpus_sha256"] == digest(CORPUS) and value["fixture_sha256"] == fixture_digest() and
            value["basis_sha256"] == digest(BASIS) and value["extension_sha256"] == digest(FIXTURE) and
            same(value["source_sha256"], reference_hashes()), "Original joined-mutation source binding differs")
    return validate_observations(value["observations"], cases)


def observe(executable, cases, env=None, original=False):
    require(Path(executable).is_file(), "Wait for successful joined-mutation compilation and linking")
    with tempfile.TemporaryDirectory(prefix="teaql_joined_write_observer_") as owned:
        result = subprocess.run([str(Path(executable).resolve())],
            input="".join(json.dumps(case) + "\n" for case in cases), text=True, capture_output=True,
            cwd=owned, env=env, timeout=180)
        require(result.returncode == 0 and (not result.stderr or original and result.stderr == SDK_NOTICE),
                "Joined-mutation observer execution failed: " + result.stderr[-2400:])
        require(not list(Path(owned).iterdir()), "Joined-mutation observer left unexpected owned outputs")
    return validate_observations([strict_json(line) for line in result.stdout.splitlines()], cases)


