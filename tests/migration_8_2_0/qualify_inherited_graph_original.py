"""Qualify a retained successful original execution after acceptance-guard fixes."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess

import inherited_graph_contract as c


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--retained-source", type=Path, required=True)
    parser.add_argument("--report-directory", type=Path, required=True)
    args = parser.parse_args()
    source = args.retained_source.resolve()
    destination = args.report_directory.resolve()
    c.require(not destination.exists(), "Completed qualification receipts are immutable")
    report_path = source / "report.json"
    report = c.strict_json(report_path.read_text())
    c.require(report["runtime_commit"] == c.COMMIT and report["original_inputs_unchanged"] is True
              and report["disposable_outputs_removed"] is True and report["reference_still_clean"] is True,
              "Retained original integrity or cleanup is incomplete")
    c.require(c.same(report["source_sha256"], c.reference_hashes()), "Retained original source differs")
    c.require(len(report["commands"]) == 2 and all(item["exit_code"] == 0 for item in report["commands"]),
              "The original compiler and observer must both have succeeded")
    c.require(c.digest(source / c.FIXTURE.name) == c.digest(c.FIXTURE) == report["fixture_sha256"]
              and c.digest(source / c.CORPUS.name) == c.digest(c.CORPUS) == report["corpus_sha256"],
              "Retained observer inputs differ")
    cases = c.validate_corpus(c.strict_json((source / c.CORPUS.name).read_text()))
    diagnostics = c.validate_original_stderr((source / "stderr.log").read_text(), cases)
    observations = c.validate_results([c.strict_json(line) for line in
                                      (source / "stdout.ndjson").read_text().splitlines()], cases)
    receipt = {"schema": "teaql.cpp.inherited_graph_observations.v1", "runtime_commit": c.COMMIT,
               "corpus_sha256": c.digest(c.CORPUS), "fixture_sha256": c.digest(c.FIXTURE),
               "source_sha256": c.reference_hashes(), "observations": observations}
    c.validate_expected(receipt, cases)
    destination.mkdir(parents=True)
    for path in [Path(__file__), Path(c.__file__)]:
        shutil.copyfile(path, destination / path.name)
    (destination / "observations.json").write_text(json.dumps(receipt, indent=2) + "\n")
    inputs = {str(path.relative_to(c.ROOT)): c.digest(path) for path in source.iterdir() if path.is_file()}
    qualification = {"schema": "teaql.cpp.inherited_graph_original_qualification.v1",
        "runtime_commit": c.COMMIT, "retained_successful_execution": str(source.relative_to(c.ROOT)),
        "retained_input_sha256": inputs, "new_original_execution_claimed": False,
        "guard_corrections": ["Admit only the complete source-defined diagnostic sequence",
                              "Admit the exact retained stale-parent optimistic-conflict display"],
        "diagnostic_scope": diagnostics, "workflows": len(cases),
        "save_observations": sum(map(len, observations)), "original_inputs_unchanged": True,
        "original_source_inputs": len(report["source_sha256"]), "disposable_outputs_removed": True,
        "observations_sha256": c.digest(destination / "observations.json")}
    (destination / "report.json").write_text(json.dumps(qualification, indent=2) + "\n")
    print(json.dumps({key: qualification[key] for key in ["workflows", "save_observations", "diagnostic_scope"]}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("Retained original graph rejected: " + str(error)) from error
