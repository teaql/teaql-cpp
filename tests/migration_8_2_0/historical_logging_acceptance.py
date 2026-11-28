#!/usr/bin/env python3
"""Consume complete original logging evidence without relabeling current runtime."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

from historical_logging_contract import original, require, validate_evidence


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--record-directory", type=Path, required=True)
    parser.add_argument("--lock", type=Path, default=original.LOCK)
    parser.add_argument("--check-test")
    parser.add_argument("--reuse-checked", action="store_true")
    args = parser.parse_args()
    lock = original.validate_lock(original.checked_json(args.lock.read_text()))
    require(args.lock.resolve() == original.LOCK.resolve(), "Select the canonical logging reference lock")
    if args.check_test is not None:
        require(args.check_test in original.NATIVE_CLOSURE+original.MODULE_CLOSURE,
                "Unknown original logging check")
    evidence = args.record_directory.resolve()
    report = evidence/"report.json"
    if report.exists():
        require(args.check_test is not None or args.reuse_checked,
                "Explicit checked reuse is required for existing logging evidence")
    else:
        require(args.check_test is None, "Original logging execution is missing")
        subprocess.run([sys.executable, "-B", str(Path(original.__file__)),
                        "--record-directory", str(evidence)], check=True)
    result = validate_evidence(original.checked_json(report.read_text()), lock, evidence, args.check_test)
    print(json.dumps(result))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (original.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("Historical logging acceptance rejected: "+str(error)) from error
