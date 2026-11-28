#!/usr/bin/env python3
"""Qualify standalone validators directly, imported and under optimized Python."""
import argparse
import contextlib
import copy
import importlib.util
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from unittest.mock import patch

import standalone_logging_contract as c


def rejects(callback):
    try:
        callback()
    except (c.ContractError, ValueError, TypeError, KeyError):
        return
    raise RuntimeError("A corrupted standalone acceptance input was admitted")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", type=Path, required=True)
    parser.add_argument("--original-test-log", type=Path, required=True)
    args = parser.parse_args()
    corpus = c.strict_json(c.CORPUS.read_text())
    cases = c.validate_corpus(corpus)
    good = c.strict_json(args.expected.read_text())
    c.validate_expected(good, cases)
    raw = args.original_test_log.read_text()
    c.validate_tests_log(raw)
    bad_corpora = [None, [], True, {}, {"schema": corpus["schema"], "cases": []}]
    for mutation in [lambda value: value.pop("schema"), lambda value: value.update(schema="invented"),
                     lambda value: value["cases"].pop(), lambda value: value["cases"].reverse(),
                     lambda value: value["cases"].append(value["cases"][0]),
                     lambda value: value["cases"][0].update(name="invented"),
                     lambda value: value["cases"][0]["input"]["env"].update(TEAQL_LOG_ENDPOINT="/tmp/escape"),
                     lambda value: value.update(extra=True)]:
        bad = copy.deepcopy(corpus)
        mutation(bad)
        bad_corpora.append(bad)
    flag_index = next(index for index, case in enumerate(cases) if case["name"] == "invalid_sql_is_omitted")
    bad = copy.deepcopy(corpus)
    bad["cases"][flag_index]["input"]["steps"][0]["invalid"] = 1
    bad_corpora.append(bad)
    bad_receipts = [None, [], {}, True]
    for key in good:
        bad = copy.deepcopy(good)
        del bad[key]
        bad_receipts.append(bad)
    for key in ["schema", "runtime_commit", "corpus_sha256", "fixture_sha256"]:
        bad = copy.deepcopy(good)
        bad[key] = "invented"
        bad_receipts.append(bad)
    for key in ["source_sha256", "observations"]:
        bad = copy.deepcopy(good)
        del bad[key][next(iter(bad[key]))]
        bad_receipts.append(bad)
    first = cases[0]["name"]
    for key in ["result", "stdout", "stderr", "files"]:
        bad = copy.deepcopy(good)
        del bad["observations"][first][key]
        bad_receipts.append(bad)
    for mutation in [lambda value: value["result"].update(source_intact=False),
                     lambda value: value["result"].update(source_intact=1),
                     lambda value: value["result"]["steps"].pop(),
                     lambda value: value["result"]["steps"][0].update(ok=1),
                     lambda value: value["result"]["steps"][0].update(op="invented"),
                     lambda value: value["files"].update({"../escape": {"kind": "directory"}}),
                     lambda value: value["files"].update({"bad": {"kind": "file", "content": False}}),
                     lambda value: value.update(stdout=False)]:
        bad = copy.deepcopy(good)
        mutation(bad["observations"][first])
        bad_receipts.append(bad)
    spec = importlib.util.spec_from_file_location("standalone_contract_imported", c.HERE/"standalone_logging_contract.py")
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    for module in [c, imported]:
        module.validate_expected(good, module.validate_corpus(corpus))
        for bad in bad_corpora:
            rejects(lambda: module.validate_corpus(bad))
        for bad in bad_receipts:
            rejects(lambda: module.validate_expected(bad, cases))
        rejects(lambda: module.validate_expected(good, cases[:-1]))
        module.validate_tests_log(raw)
        for bad in [raw+raw, raw.replace("4 passed", "0 passed"), raw.replace("0 failed", "1 failed"),
                    raw.replace("raw_audit_output_requires_full_with_payload_level", "invented")]:
            rejects(lambda: module.validate_tests_log(bad))
        for bad in ['{"x":1,"x":2}', '{"x":NaN}', '{"x":Infinity}']:
            rejects(lambda: module.strict_json(bad))

    cli_controls = 0
    with tempfile.TemporaryDirectory(prefix="teaql_standalone_logging_controls_") as directory:
        owned = Path(directory)
        marker = owned / "executed"
        fake = owned / "candidate"
        fake.write_text("#!/usr/bin/env python3\nfrom pathlib import Path\nPath("+repr(str(marker))+").write_text('executed')\n")
        fake.chmod(0o700)
        corrupt = owned / "corrupt.json"
        corrupt.write_text("{}")
        flags = ["-O"] if sys.flags.optimize else []
        for module in [c, imported]:
            rejects(lambda: module.observe(fake, {"name": "invented"}))
        commands = [
            [sys.executable, *flags, str(c.HERE/"compare_standalone_logging.py"), "--cpp", str(fake),
             "--expected", str(args.expected), "--corpus", str(corrupt), "--report", str(owned/"comparison.json")],
            [sys.executable, *flags, str(c.HERE/"compare_standalone_logging.py"), "--cpp", str(fake),
             "--expected", str(corrupt), "--report", str(owned/"comparison.json")],
            [sys.executable, *flags, str(c.HERE/"run_standalone_logging_oracle.py"),
             "--corpus", str(corrupt), "--report-directory", str(owned/"original")],
        ]
        for command in commands:
            result = subprocess.run(command, capture_output=True, text=True)
            if result.returncode == 0 or "standalone" not in result.stderr:
                raise RuntimeError("Corrupt standalone CLI input was not rejected before execution")
            cli_controls += 1
        runner = c.HERE/"run_runtime_logging_context_native.py"
        invalid = subprocess.run([sys.executable, *flags, str(runner), "--cpp", str(fake),
                                  "--contract", "invented"], capture_output=True, text=True)
        if invalid.returncode != 2 or "invalid choice" not in invalid.stderr:
            raise RuntimeError("Unknown Context contract was not rejected before execution")
        cli_controls += 1
        if marker.exists() or (owned/"comparison.json").exists() or (owned/"original").exists():
            raise RuntimeError("Invalid standalone input caused execution or output publication")
        fake.write_text("#!/usr/bin/env python3\nimport json,os,sys\nfrom pathlib import Path\n"
            "if len(sys.argv)!=3 or sys.argv[1]!='cache_poison' or sys.argv[2]!=os.getcwd(): raise SystemExit(1)\n"
            "Path("+repr(str(marker))+").write_text(json.dumps({'directory':os.getcwd(),'endpoint':os.environ.get('TEAQL_LOG_ENDPOINT')}))\n")
        native_spec = importlib.util.spec_from_file_location("standalone_context_runner_imported", runner)
        native = importlib.util.module_from_spec(native_spec)
        native_spec.loader.exec_module(native)
        with patch.object(sys, "argv", [str(runner), "--cpp", str(fake), "--contract", "cache_poison"]):
            with contextlib.redirect_stdout(io.StringIO()):
                if native.main() != 0:
                    raise RuntimeError("Imported Context runner did not accept the new valid contract")
        forwarded = json.loads(marker.read_text())
        if forwarded["endpoint"] != "default.log" or Path(forwarded["directory"]).exists():
            raise RuntimeError("Context runner did not isolate and reclaim its owned fixture")
        valid = subprocess.run([sys.executable, *flags, str(runner), "--cpp", str(fake),
                                "--contract", "cache_poison"], capture_output=True, text=True)
        if valid.returncode != 0 or Path(json.loads(marker.read_text())["directory"]).exists():
            raise RuntimeError("Valid Context CLI forwarding or owned cleanup failed")
    print(json.dumps({"optimized": sys.flags.optimize, "invalid_corpora": len(bad_corpora),
        "invalid_receipts": len(bad_receipts), "imported_helpers": True,
        "invalid_original_logs": 4, "invalid_json_protocols": 3,
        "cli_rejections_before_execution": cli_controls, "valid_context_runner_cli_and_import": True,
        "owned_fixtures_removed": not owned.exists()}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, RuntimeError) as error:
        raise SystemExit(str(error)) from error
