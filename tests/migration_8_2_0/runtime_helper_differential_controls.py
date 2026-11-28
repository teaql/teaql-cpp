#!/usr/bin/env python3
"""Exercise original-plan admission helpers under ordinary and optimized Python."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from compare_model_json import ContractError, checked_json, equivalent
from compare_runtime_helper_differential import digest, validate
from run_runtime_helper_differential_oracle import corpus_inputs

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent


def main(expected_path):
    commit = checked_json((ROOT / "migration_targets.lock.json").read_text())["runtime"]["commit"]
    cases = corpus_inputs(HERE / "runtime_helper_differential_corpus.json", commit)
    original = checked_json(expected_path.read_text())
    args = (cases, commit, digest(HERE / "runtime_helper_differential_corpus.json"), digest(HERE / "original_runtime_helper.rs"))
    if len(validate(original, *args)) != len(cases):
        raise ContractError("Positive original admission did not cover all cases")
    changes = []
    for key in ["schema", "runtime_commit", "corpus_sha256", "fixture_sha256"]:
        bad = copy.deepcopy(original)
        bad[key] = "corrupted"
        changes.append(bad)
    for mode in ["missing", "duplicate", "reordered", "extra", "invalid_output"]:
        bad = copy.deepcopy(original)
        if mode == "missing": bad["observations"].pop()
        elif mode == "duplicate": bad["observations"][1] = bad["observations"][0]
        elif mode == "reordered": bad["observations"].reverse()
        elif mode == "extra": bad["observations"][0]["ignored"] = True
        else: bad["observations"][0]["output"] = []
        changes.append(bad)
    for bad in changes:
        try:
            validate(bad, *args)
        except ContractError:
            continue
        raise ContractError("Corrupt original outcomes were accepted")
    try:
        checked_json('{"name":1,"name":2}')
    except ContractError:
        pass
    else:
        raise ContractError("Duplicate JSON keys were accepted")
    if equivalent({"ok": True}, {"ok": 1}):
        raise ContractError("Boolean and integer results must remain distinct")
    corpus = checked_json((HERE / "runtime_helper_differential_corpus.json").read_text())
    corpus_bad = []
    for key, value in [("schema", "wrong"), ("runtime_commit", "wrong"), ("cases", []),
                       ("cases", [{"name": "x", "input": []}]),
                       ("cases", [{"name": "", "input": {}}]),
                       ("cases", [corpus["cases"][0], corpus["cases"][0]])]:
        bad = copy.deepcopy(corpus)
        bad[key] = value
        corpus_bad.append(bad)
    for key, value in [("unknown", True), ("marker", 1), ("alias", False), ("action", []),
                       ("action", "unknown"), ("nested", -1), ("nested", True), ("nested", 3)]:
        bad = copy.deepcopy(corpus)
        bad["cases"][0]["input"][key] = value
        corpus_bad.append(bad)
    with tempfile.TemporaryDirectory(prefix="teaql_runtime_helper_differential_controls_") as directory:
        owned = Path(directory)
        path = owned / "corpus.json"
        for bad in corpus_bad:
            path.write_text(json.dumps(bad))
            try:
                corpus_inputs(path, commit)
            except ContractError:
                continue
            raise ContractError("Malformed imported corpus inputs were accepted")
        original_path = owned / "original_observations.json"
        bad = copy.deepcopy(original)
        bad["observations"][0]["output"]["sql"] = "CORRUPTED SQL"
        original_path.write_text(json.dumps(bad))
        (owned / "report.json").write_bytes((expected_path.parent / "report.json").read_bytes())
        flags = ["-O"] if sys.flags.optimize else []
        rejected = subprocess.run([sys.executable, *flags, str(HERE / "compare_runtime_helper_differential.py"),
                                   "--cpp", sys.executable, "--expected", str(original_path)],
                                  capture_output=True, text=True, timeout=30)
        if rejected.returncode == 0 or "bind the retained outcomes" not in rejected.stderr:
            raise ContractError("CLI must reject changed original outcomes before executing a candidate")
    print(f"Validated {len(cases)} original cases and {len(changes) + len(corpus_bad) + 3} corruption controls")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=Path, required=True)
    main(parser.parse_args().expected.resolve())
