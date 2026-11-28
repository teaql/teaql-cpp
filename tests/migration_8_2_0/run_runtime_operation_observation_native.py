#!/usr/bin/env python3
"""Run request-observation contracts in owned directories and preserve child failures."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--contract", choices=["classification", "lifecycle", "panic", "close", "isolation", "bindings", "save_entry", "query_entry", "branch", "move_only", "entry_branch"], required=True)
    args = parser.parse_args()
    environment = dict(os.environ)
    environment.update({"TEAQL_LOG_ENDPOINT": "off", "TEAQL_TELEMETRY_ENABLED": "false"})
    with tempfile.TemporaryDirectory(prefix="teaql_runtime_request_" + args.contract + "_") as directory:
        completed = subprocess.run([str(args.cpp.resolve()), args.contract, directory], cwd=directory,
                                   env=environment, text=True, capture_output=True, timeout=45)
    if completed.returncode or "AddressSanitizer" in completed.stderr or "runtime error:" in completed.stderr:
        raise RuntimeError("Request observation failed: " + completed.stderr[-2200:])
    print(completed.stdout.strip())


if __name__ == "__main__":
    main()
