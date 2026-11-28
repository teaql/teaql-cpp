"""Reject corrupted graph receipts under ordinary and optimized imported use."""
import argparse
import copy
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import inherited_graph_contract as c


def rejected(function, label):
    try:
        function()
    except c.ContractError:
        return
    raise c.ContractError("Corruption was accepted: " + label)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    original = c.strict_json(args.expected.read_text())
    observations = c.validate_expected(original, cases)
    imported = 0
    for key in ["schema", "runtime_commit", "corpus_sha256", "fixture_sha256"]:
        bad = copy.deepcopy(original)
        bad[key] = "corrupted"
        rejected(lambda: c.validate_expected(bad, cases), key)
        imported += 1
    bad = copy.deepcopy(original)
    bad["source_sha256"][next(iter(bad["source_sha256"]))] = "wrong"
    rejected(lambda: c.validate_expected(bad, cases), "source hash")
    imported += 1
    for name, mutate in [
        ("missing workflow", lambda values: values.pop()),
        ("missing Save", lambda values: values[0].pop()),
        ("duplicate step", lambda values: values[0][1].update(step="Create inherited object")),
        ("boolean identity", lambda values: values[0][0]["view"].update(id=True)),
        ("zero version", lambda values: values[0][0]["view"].update(version=0)),
        ("numeric name", lambda values: values[0][0]["view"].update(name=7)),
        ("outcome reversal", lambda values: values[0][0].update(ok=False)),
        ("unknown metadata", lambda values: values[0][0].update(untrusted=True)),
        ("physical boolean version", lambda values: values[0][0]["rows"]["School"].update(version=True)),
        ("missing physical column", lambda values: values[0][0]["rows"]["School"].pop("name")),
        ("hidden child storage", lambda values: values[7][0]["rows"].update(TrainingAcademy=None)),
        ("Policy provenance", lambda values: values[0][0]["governance"]["plans"][0].update(reason="forged")),
        ("Policy boolean version", lambda values: values[0][0]["governance"]["plans"][0]["operations"][0].update(original_version=True)),
        ("unknown audit kind", lambda values: values[0][0]["governance"]["audits"][0].update(kind="Other")),
        ("untyped privacy bit", lambda values: values[0][0]["governance"]["audits"][0]["fields"][0].update(masked=1)),
        ("invalid privacy length", lambda values: values[0][0]["governance"]["audits"][0]["fields"][0].update(raw_length=-1)),
        ("invalid safe value", lambda values: values[0][0]["governance"]["audits"][0]["fields"][0].update(value=[])),
        ("unknown error", lambda values: values[0][3]["error"].update(kind="Other")),
        ("missing check location", lambda values: values[0][4]["error"]["checks"][0].pop("path")),
    ]:
        bad = copy.deepcopy(observations)
        mutate(bad)
        rejected(lambda: c.validate_results(bad, cases, source_model=True), name)
        imported += 1
    semantic = 0
    for mutate in [
        lambda values: values[0][0]["rows"]["School"].update(name="wrong persisted name"),
        lambda values: values[0][0]["view"].update(runtime="School"),
        lambda values: values[0][0]["governance"]["plans"][0]["operations"][0]["values"].update(name="wrong reviewed name"),
        lambda values: values[0][0]["governance"]["audits"][0]["fields"][0].update(masked=True),
        lambda values: values[0][0]["governance"]["audits"][0]["reasons"][0].update(comment="wrong audit intent"),
        lambda values: values[0][4]["error"]["checks"].append({"rule":"required", "path":"unknown_field"}),
        lambda values: values[6][1]["rows"]["Platform"].update(version=2),
    ]:
        bad = copy.deepcopy(observations)
        mutate(bad)
        c.validate_results(bad, cases, source_model=True)
        c.require(not c.same(c.projection(observations), c.projection(bad)), "Semantic difference was hidden")
        semantic += 1
    retained = args.expected.parent
    stderr = (retained / "stderr.log").read_text()
    c.validate_original_stderr(stderr, cases)
    diagnostics = 0
    for bad in ["", stderr + "UNKNOWN\n", stderr.replace(c.SDK_NOTICE, "unknown notice"),
                stderr + c.SDK_NOTICE + "\n", stderr.replace("CHECKER_MESSAGE_LABEL_FALLBACK\n", "", 1)]:
        rejected(lambda: c.validate_original_stderr(bad, cases), "diagnostic projection")
        diagnostics += 1
    candidate_stderr = "".join("CHECKER_MESSAGE_LABEL_FALLBACK\n" for case in cases
                               if case["input"]["scenario"] in {
                                   "lifecycle", "governance", "partial_parent", "recovery_rejection"})
    c.require(c.validate_candidate_stderr(candidate_stderr, cases)
              == {"checker_label_fallback_diagnostics": 12}, "Complete current Checker diagnostics")
    candidate_diagnostics = 0
    for bad in ["", candidate_stderr + "UNKNOWN\n", candidate_stderr[:-1],
                candidate_stderr.replace("CHECKER_MESSAGE_LABEL_FALLBACK\n", "", 1),
                candidate_stderr + "CHECKER_MESSAGE_LABEL_FALLBACK\n",
                candidate_stderr.replace("LABEL_FALLBACK", "GENERIC_RULE"), None, 12]:
        rejected(lambda: c.validate_candidate_stderr(bad, cases), "current Checker diagnostics")
        candidate_diagnostics += 1
    rejected(lambda: c.validate_candidate_stderr(candidate_stderr, cases[:-1]),
             "incomplete current diagnostic case set")
    candidate_diagnostics += 1
    for bad in ['{"duplicate":1,"duplicate":2}', '{"value":NaN}', '{"value":Infinity}']:
        rejected(lambda: c.strict_json(bad), "JSON")
        imported += 1
    candidate = copy.deepcopy(observations)
    for case, workflow in zip(cases, candidate):
        for step in workflow:
            if step["error"]:
                step["error"]["checks"] = [check for check in step["error"]["checks"]
                                            if check["path"] not in {"student_capacity", "school_type"}]
            if (case["name"], step["step"]) in c.RECOVERY_FIX_CASES:
                step["governance"]["checkers"] = []
            if (case["name"], step["step"]) in c.RECOVERY_ADMISSION_CASES:
                step["governance"]["plans"] = []
    comparison = c.compare_results(observations, candidate, cases)
    c.require(comparison["exact_observations"] == 93 and
              comparison["accepted_exception_observations"] == 15, "Valid exception set differs")
    exception_corruptions = 0
    for mutate in [
        lambda source, values: values[0][7]["governance"].update(checkers=["Academy"]),
        lambda source, values: values[0][7]["governance"].update(checkers=["School"]),
        lambda source, values: source[0][7]["governance"].update(checkers=[]),
        lambda source, values: source[0][7]["governance"].update(checkers=["School"]),
        lambda source, values: values[0][0]["governance"].update(checkers=["unauthorized"]),
        lambda source, values: values[0][7]["rows"]["School"].update(name="forged"),
        lambda source, values: values[0][7]["governance"]["audits"][0]["fields"][0].update(value="forged"),
    ]:
        source, values = copy.deepcopy(observations), copy.deepcopy(candidate)
        mutate(source, values)
        rejected(lambda: c.compare_results(source, values, cases), "recovery Fix exception")
        exception_corruptions += 1
    rejected(lambda: c.compare_results(observations, candidate, cases[:-1]), "canonical case set")
    exception_corruptions += 1
    admission_corruptions = 0
    for mutate in [
        lambda source, values: values[0][11]["governance"].update(plans=copy.deepcopy(source[0][11]["governance"]["plans"])),
        lambda source, values: source[0][11]["governance"].update(plans=[]),
        lambda source, values: source[0][11]["governance"]["plans"][0]["operations"][0].update(original_version=8),
        lambda source, values: source[0][11]["governance"]["plans"][0]["operations"][0].update(entity="School"),
        lambda source, values: source[0][11]["governance"]["plans"][0]["operations"][0]["values"].update(name="forged"),
        lambda source, values: values[0][11]["rows"]["School"].update(version=8),
        lambda source, values: values[0][11]["error"]["checks"][0].update(rule="forged"),
    ]:
        source, values = copy.deepcopy(observations), copy.deepcopy(candidate)
        mutate(source, values)
        rejected(lambda: c.compare_results(source, values, cases), "recovery admission exception")
        admission_corruptions += 1
    with tempfile.TemporaryDirectory(prefix="teaql_graph_gate_controls_") as temporary:
        owned = Path(temporary)
        stamp = owned / "executed"
        binary = owned / "candidate"
        binary.write_text("#!/bin/sh\ntouch '" + str(stamp) + "'\n")
        binary.chmod(0o700)
        invalid = owned / "invalid.json"
        bad = copy.deepcopy(original)
        bad["runtime_commit"] = "wrong"
        invalid.write_text(json.dumps(bad))
        flags = ["-O"] if sys.flags.optimize else []
        result = subprocess.run([sys.executable, *flags, str(Path(c.__file__)), "--cpp", str(binary),
                                 "--expected", str(invalid)], capture_output=True, text=True)
        c.require(result.returncode != 0 and not stamp.exists(), "Invalid receipt reached execution")
    c.require(not owned.exists(), "Control output cleanup failed")
    print(json.dumps({"optimized": bool(sys.flags.optimize), "valid_source_observations":sum(map(len, observations)),
                      "imported_corruptions_rejected":imported, "semantic_corruptions_rejected":semantic,
                      "diagnostic_corruptions_rejected":diagnostics,
                      "candidate_diagnostic_corruptions_rejected":candidate_diagnostics, "invalid_receipt_blocked_before_execution":True,
                      "exception_corruptions_rejected":exception_corruptions,
                      "admission_corruptions_rejected":admission_corruptions,
                      "valid_exact_observations":comparison["exact_observations"],
                      "valid_accepted_exception_observations":comparison["accepted_exception_observations"],
                      "owned_outputs_removed":True}))


if __name__ == "__main__":
    main()
