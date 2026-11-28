"""Source-bound governed inheritance observations and optimization-safe checks."""
import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

from stream_capture_decision_contract import ContractError, same, strict_json

ROOT = Path(__file__).resolve().parents[2]
COMMIT = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
CORPUS = ROOT / "tests/parity/inherited_graph_corpus_8_2_0.json"
FIXTURE = ROOT / "tests/parity/inherited_graph_differential_8_2_0_original.rs"
STEPS = {
    "lifecycle": ["Create inherited object", "Save unchanged parent view", "Update child view",
                  "Reject stale child", "Reject partial child", "Update parent view",
                  "Delete inherited object", "Recover without scalar edits", "Reject stale recovery",
                  "Delete recovered object", "Recover with scalar edits", "Reject live recovery"],
    "governance": ["Create inherited object", "Repair parent business value", "Reject denied parent plan",
                   "Retry denied parent plan", "Reject Checker finding"],
    "partial_parent": ["Create inherited object", "Reject partial parent"],
    "stale_parent": ["Create inherited object", "Update child own field", "Reject stale parent"],
    "recovery_rejection": ["Create inherited object", "Delete inherited object", "Reject partial recovery",
                           "Recover without scalar edits", "Reject live recovery"],
    "fix_denial_retry": ["Create inherited object", "Deny repaired parent plan", "Retry repaired parent plan"],
    "rollback_retry": ["Create inherited object", "Roll back a late graph failure", "Retry the retained graph"],
    "deep": ["Create inherited object", "Update parent view", "Update every declaring table"],
}


def require(condition, message):
    if not condition:
        raise ContractError(message)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def canonical_cases():
    return [{"name": f"graph_{index}_{scenario}", "input": {"scenario": scenario, "name": name}}
            for index, name in enumerate(["Shared academy", "O'Brien \"academy\"", "\u5b66\u9662 \u03a9"])
            for scenario in STEPS]


def validate_corpus(value):
    require(same(value, {"schema": "teaql.cpp.inherited_graph_corpus.v1", "runtime_commit": COMMIT,
                         "cases": canonical_cases()}), "The complete canonical graph corpus is required")
    return value["cases"]


SDK_NOTICE = "TeaQL telemetry: supported, disabled. Enable full masked diagnostics with TEAQL_TELEMETRY_ENABLED=true TEAQL_TELEMETRY_SERVICE_NAME=<application-name> TEAQL_TELEMETRY_OTLP_ENDPOINT=<collector-url>"


def validate_original_stderr(value, cases):
    require(type(value) is str, "Original diagnostic text is required")
    expected = [SDK_NOTICE]
    for case in cases:
        expected += ["[TeaQL][MUTATION-POLICY-001] request=Platform.saveGraph source=GeneratedDefault approval=NotApplicable",
                     "[TeaQL][MUTATION-POLICY-001] request=SchoolType.saveGraph source=GeneratedDefault approval=NotApplicable"]
        if case["input"]["scenario"] in {"lifecycle", "recovery_rejection"}:
            expected.append("CHECKER_MESSAGE_LABEL_FALLBACK")
    require(value == "\n".join(expected) + "\n", "Original diagnostic sequence differs")
    return {"excluded_standard_sdk_startup_notice": 1,
            "generated_fixture_bootstrap_policy_notices": len(cases) * 2,
            "generated_fixture_label_fallback_notices": sum(case["input"]["scenario"] in {
                "lifecycle", "recovery_rejection"} for case in cases)}


def reference_hashes():
    reference = ROOT / ".reference/teaql_rs_8_2_0"
    names = subprocess.check_output(["git", "-C", str(reference), "ls-files", "*.rs", "Cargo.lock",
                                     "**/Cargo.lock", "Cargo.toml", "**/Cargo.toml"], text=True).splitlines()
    return {name: digest(reference / name) for name in names}


def validate_results(results, cases, *, source_model=False):
    require(type(results) is list and len(results) == len(cases), "Incomplete graph workflows")
    for workflow, case in zip(results, cases):
        steps = STEPS[case["input"]["scenario"]]
        require(type(workflow) is list and len(workflow) == len(steps), "Incomplete graph operations")
        for value, step in zip(workflow, steps):
            require(type(value) is dict and set(value) == {"step", "ok", "view", "error", "rows", "governance"},
                    "Malformed graph operation")
            require(value["step"] == step and type(value["ok"]) is bool, "Graph operation identity differs")
            should_succeed = not step.startswith(("Reject", "Deny", "Roll back"))
            require(value["ok"] == should_succeed, "Unexpected graph success/failure boundary: " + step)
            if value["ok"]:
                view = value["view"]
                require(value["error"] is None and type(view) is dict and set(view) == {
                    "static", "runtime", "id", "version", "name"}, "Malformed saved typed view")
                require(view["static"] in {"Platform", "School", "Academy", "TrainingAcademy"}
                        and type(view["runtime"]) is str and type(view["id"]) is int and view["id"] > 0
                        and type(view["version"]) is int and view["version"] != 0
                        and type(view["name"]) is str, "Invalid saved view values")
            else:
                error = value["error"]
                require(value["view"] is None and type(error) is dict
                        and set(error) == {"kind", "message", "checks"}
                        and (error["kind"] in {"Check", "Policy", "Graph"} or
                             (step == "Reject stale parent" and error["kind"] == "Other"
                              and error["message"] == "optimistic lock conflict on School(1)"
                              and error["checks"] == []))
                        and type(error["message"]) is str and error["message"]
                        and type(error["checks"]) is list, "Malformed graph rejection")
                for check in error["checks"]:
                    require(type(check) is dict and set(check) == {"rule", "path"}
                            and type(check["rule"]) is str and type(check["path"]) is str,
                            "Malformed checker location")
                if not source_model:
                    require(all(check["path"] not in {"student_capacity", "school_type"}
                                for check in error["checks"]), "Candidate reported a field absent from its model")
            require(type(value["rows"]) is dict and set(value["rows"]) == {
                "Platform", "School", "Academy", "TrainingAcademy"}, "Incomplete physical storage observation")
            for entity, columns in {"Platform": {"id", "version", "name"},
                                    "School": {"id", "version", "name", "platform_id"},
                                    "Academy": {"id", "campus_code"},
                                    "TrainingAcademy": {"id", "specialty"}}.items():
                row = value["rows"][entity]
                require((row is None and entity == "TrainingAcademy") or
                        (type(row) is dict and set(row) == columns and type(row["id"]) is int),
                        "Malformed physical row: " + entity)
                if row is not None:
                    require(row["id"] > 0 and all(type(row[key]) is str for key in columns & {
                        "name", "campus_code", "specialty"}), "Invalid physical string or identity")
                    if "version" in columns:
                        require(type(row["version"]) is int and row["version"] != 0, "Invalid physical version")
                    if "platform_id" in columns:
                        require(type(row["platform_id"]) is int and row["platform_id"] > 0, "Invalid graph reference")
                require(entity != "TrainingAcademy" or (row is not None) == (case["input"]["scenario"] == "deep"),
                        "Unexpected inherited storage presence")
            governance = value["governance"]
            require(type(governance) is dict and set(governance) == {"plans", "audits", "checkers"}
                    and all(type(governance[key]) is list for key in governance), "Malformed governance evidence")
            require(all(type(name) is str for name in governance["checkers"]), "Malformed checker dispatch")
            for plan in governance["plans"]:
                require(type(plan) is dict and set(plan) == {"root", "reason", "operations"}
                        and type(plan["root"]) is str and plan["reason"] == step
                        and type(plan["operations"]) is list, "Malformed immutable Policy plan")
                for operation in plan["operations"]:
                    require(type(operation) is dict and set(operation) == {
                        "entity", "id", "original_version", "values"}
                        and type(operation["entity"]) is str and type(operation["id"]) is int
                        and (operation["original_version"] is None or type(operation["original_version"]) is int)
                        and type(operation["values"]) is dict, "Malformed Policy operation")
            for audit in governance["audits"]:
                require(type(audit) is dict and set(audit) == {"kind", "entity", "id", "fields", "reasons"}
                        and audit["kind"] in {"Created", "Updated", "Deleted", "Recovered"}
                        and type(audit["entity"]) is str and type(audit["fields"]) is list
                        and (audit["id"] is None or type(audit["id"]) is int)
                        and type(audit["reasons"]) is list, "Malformed committed safe audit")
                for field in audit["fields"]:
                    require(type(field) is dict and set(field) == {
                        "name", "value", "masked", "truncated", "raw_length", "output_length", "mask_reason", "truncate_reason"}
                        and type(field["name"]) is str and type(field["masked"]) is bool
                        and type(field["truncated"]) is bool, "Malformed safe audit field")
                    require(field["value"] is None or type(field["value"]) is str, "Invalid safe value")
                    for length in ["raw_length", "output_length"]:
                        require(field[length] is None or (type(field[length]) is int and field[length] >= 0),
                                "Invalid safe length")
                    for reason in ["mask_reason", "truncate_reason"]:
                        require(field[reason] is None or type(field[reason]) is str, "Invalid safe reason")
                for reason in audit["reasons"]:
                    require(type(reason) is dict and set(reason) == {"entity", "comment"}
                            and type(reason["entity"]) is str and type(reason["comment"]) is str,
                            "Malformed audit lineage")
    return results


def projection(results):
    output = copy.deepcopy(results)
    for workflow in output:
        for step in workflow:
            error = step["error"]
            if error and error["kind"] == "Check":
                # The original model has additional fields and presentation labels.
                error.pop("message")
                error["checks"] = [check for check in error["checks"]
                                   if check["path"] not in {"student_capacity", "school_type"}]
    return output


RECOVERY_FIX_EXCEPTION = "RECOVERY_NUMERIC_REPRESENTATION_FIX_8_2_0"
RECOVERY_FIX_CASES = {(f"graph_{index}_{scenario}", step)
                      for index in range(3)
                      for scenario, steps in {
                          "lifecycle": ["Recover without scalar edits", "Reject stale recovery", "Reject live recovery"],
                          "recovery_rejection": ["Recover without scalar edits", "Reject live recovery"]}.items()
                      for step in steps}


RECOVERY_ADMISSION_EXCEPTION = "RECOVERY_ADMISSION_BEFORE_POLICY_8_2_0"
RECOVERY_ADMISSION_CASES = {(f"graph_{index}_{scenario}", "Reject live recovery")
                            for index in range(3) for scenario in ["lifecycle", "recovery_rejection"]}


def compare_results(original, actual, cases):
    require(same(cases, canonical_cases()), "Comparison requires the complete canonical cases")
    validate_results(original, cases, source_model=True)
    validate_results(actual, cases)
    exceptions, admission_exceptions = [], []
    exact = 0
    for case, expected, observed in zip(cases, projection(original), projection(actual)):
        for left, right in zip(expected, observed):
            if same(left, right):
                exact += 1
                continue
            identity = (case["name"], left["step"])
            require(identity in RECOVERY_FIX_CASES, "Shared governed graph observations differ")
            a, b = copy.deepcopy(left), copy.deepcopy(right)
            require(a["governance"].pop("checkers") == ["Academy"]
                    and b["governance"].pop("checkers") == [], "Recovery Fix callback differs")
            exceptions.append({"case": identity[0], "step": identity[1], "exception": RECOVERY_FIX_EXCEPTION})
            if identity in RECOVERY_ADMISSION_CASES:
                version = 7 if case["input"]["scenario"] == "lifecycle" else 3
                expected_plan = [{"root": "Academy", "reason": "Reject live recovery", "operations": [
                    {"entity": "Academy", "id": 1, "original_version": version, "values": {}}]}]
                require(same(a["governance"].pop("plans"), expected_plan)
                        and b["governance"].pop("plans") == [], "Recovery admission Policy order differs")
                admission_exceptions.append({"case": identity[0], "step": identity[1],
                                             "exception": RECOVERY_ADMISSION_EXCEPTION})
            require(same(a, b), "Recovery exceptions cannot conceal another difference")
    require(exact == 93 and len(exceptions) == 15 and
            {(value["case"], value["step"]) for value in exceptions} == RECOVERY_FIX_CASES and
            len(admission_exceptions) == 6 and
            {(value["case"], value["step"]) for value in admission_exceptions} == RECOVERY_ADMISSION_CASES,
            "The declared C++ recovery behavior differs")
    return {"workflows": len(cases), "save_observations": 108, "exact_observations": exact,
            "accepted_exception_observations": len(exceptions), "exceptions": exceptions,
            "recovery_admission_exception_observations": len(admission_exceptions),
            "admission_exceptions": admission_exceptions}


def validate_expected(value, cases):
    require(type(value) is dict and set(value) == {"schema", "runtime_commit", "corpus_sha256",
            "fixture_sha256", "source_sha256", "observations"}, "Malformed original graph receipt")
    require(value["schema"] == "teaql.cpp.inherited_graph_observations.v1"
            and value["runtime_commit"] == COMMIT and value["corpus_sha256"] == digest(CORPUS)
            and value["fixture_sha256"] == digest(FIXTURE)
            and same(value["source_sha256"], reference_hashes()), "Graph reference provenance differs")
    return validate_results(value["observations"], cases, source_model=True)


def validate_candidate_stderr(value, cases):
    require(same(cases, canonical_cases()), "Complete canonical diagnostic case set required")
    expected = "".join("CHECKER_MESSAGE_LABEL_FALLBACK\n" for case in cases
                       if case["input"]["scenario"] in {
                           "lifecycle", "governance", "partial_parent", "recovery_rejection"})
    require(type(value) is str and value == expected, "Candidate Checker diagnostic sequence differs")
    return {"checker_label_fallback_diagnostics": len(expected.splitlines())}


def candidate(binary, cases):
    environment = dict(os.environ, TEAQL_LOG_ENDPOINT="off", TEAQL_TELEMETRY_ENABLED="false")
    result = subprocess.run([str(binary)], input="".join(json.dumps(case["input"]) + "\n" for case in cases),
                            text=True, capture_output=True, env=environment, timeout=180)
    require(result.returncode == 0, "Candidate graph process failed")
    validate_candidate_stderr(result.stderr, cases)
    return validate_results([strict_json(line) for line in result.stdout.splitlines()], cases)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    cases = validate_corpus(strict_json(CORPUS.read_text()))
    original = validate_expected(strict_json(args.expected.read_text()), cases)
    actual = candidate(args.cpp, cases)
    result = compare_results(original, actual, cases)
    result["optimized"] = bool(sys.flags.optimize)
    print(json.dumps(result))


if __name__ == "__main__":
    try:
        main()
    except (ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("Inherited graph rejected: " + str(error)) from error
