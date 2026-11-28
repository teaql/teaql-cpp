#!/usr/bin/env python3
"""Execute owned generated-stream contracts with ordinary/optimized evidence controls."""
import argparse
import importlib.util
import os
from pathlib import Path
import subprocess
import tempfile

SUCCESS = "Generated stream observation passed"


def validate_result(returncode, stdout, stderr):
    if type(returncode) is not int or type(stdout) is not str or type(stderr) is not str:
        raise ValueError("Generated-stream evidence requires an exit code and text output")
    if returncode or "AddressSanitizer" in stderr or "runtime error:" in stderr:
        raise ValueError("Generated-stream contracts failed: " + stderr[-2400:])
    if stdout.strip() != SUCCESS:
        raise ValueError("Generated-stream contracts did not report completed acceptance")


def controls():
    specification = importlib.util.spec_from_file_location("imported_generated_native", __file__)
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
            raise RuntimeError("Corrupt generated-stream evidence was accepted")
    print("Generated-stream controls: eight corrupt results rejected, direct and imported")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--cpp", type=Path)
    mode.add_argument("--controls", action="store_true")
    parser.add_argument("--contract", choices=["lifecycle", "cancellation", "publication", "configuration", "close", "faults", "facade"])
    args = parser.parse_args()
    if args.controls:
        if args.contract:
            parser.error("Controls do not select a C++ contract")
        controls()
        return
    if not args.contract:
        parser.error("A C++ executable requires --contract")
    environment = dict(os.environ)
    environment.update({"TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"})
    with tempfile.TemporaryDirectory(prefix="teaql_generated_stream_" + args.contract + "_") as directory:
        result = subprocess.run([str(args.cpp.resolve()), args.contract, directory], cwd=directory,
                                env=environment, text=True, capture_output=True, timeout=45)
    validate_result(result.returncode, result.stdout, result.stderr)
    print(result.stdout.strip())


if __name__ == "__main__":
    main()
