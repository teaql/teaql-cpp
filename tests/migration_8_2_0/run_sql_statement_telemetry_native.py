#!/usr/bin/env python3
"""Run the physical statement contracts in an owned, automatically removed workspace."""
import argparse
import importlib.util
import os
from pathlib import Path
import subprocess
import tempfile

SUCCESS = "Poll bindings, adapter failures and actual SQLite telemetry passed"


def validate_result(returncode, stdout, stderr):
    if type(returncode) is not int or type(stdout) is not str or type(stderr) is not str:
        raise ValueError("Physical statement results require a process exit code and text output")
    if returncode or "AddressSanitizer" in stderr or "runtime error:" in stderr:
        raise ValueError("Physical statement contracts failed: " + stderr[-2400:])
    if stdout.strip() != SUCCESS:
        raise ValueError("Physical statement contracts did not report completed acceptance")


def controls():
    specification = importlib.util.spec_from_file_location("imported_statement_native", __file__)
    imported = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(imported)
    invalid = [(1, SUCCESS, ""), (0, "", ""), (0, SUCCESS + "\nextra output", ""),
               (0, SUCCESS, "AddressSanitizer: use-after-free"),
               (0, SUCCESS, "runtime error: null pointer"), (False, SUCCESS, ""),
               (0, None, ""), (0, SUCCESS, None)]
    for validator in [validate_result, imported.validate_result]:
        validator(0, SUCCESS + "\n", "")
        for result in invalid:
            try:
                validator(*result)
            except ValueError:
                continue
            raise RuntimeError("Corrupt physical statement evidence was accepted")
    print("Physical statement controls: eight corrupt results rejected, direct and imported")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--cpp", type=Path)
    mode.add_argument("--controls", action="store_true")
    args = parser.parse_args()
    if args.controls:
        controls()
        return
    environment = dict(os.environ)
    environment.update({"TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"})
    with tempfile.TemporaryDirectory(prefix="teaql_sql_statement_") as directory:
        result = subprocess.run([str(args.cpp.resolve())], cwd=directory, env=environment,
                                text=True, capture_output=True, timeout=45)
    validate_result(result.returncode, result.stdout, result.stderr)
    print(result.stdout.strip())


if __name__ == "__main__":
    main()
