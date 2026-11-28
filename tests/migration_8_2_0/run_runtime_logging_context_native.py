#!/usr/bin/env python3
"""Run native Context assembly checks inside an explicitly owned destination."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

KEYS = ["TEAQL_DOMAIN", "TEAQL_LOG_FORMAT", "TEAQL_LOG_ENDPOINT", "TEAQL_LOG_MAX_SIZE", "TEAQL_LOG_MAX_FILES"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--contract", choices=["defaults", "keys", "injected", "scoped", "failure", "cache_growth", "cache_poison"], required=True)
    args = parser.parse_args()
    env = os.environ.copy()
    for key in KEYS:
        env.pop(key, None)
    env["TEAQL_LOG_ENDPOINT"] = "default.log"
    with tempfile.TemporaryDirectory(prefix="teaql_context_logging_native_" + args.contract + "_") as directory:
        subprocess.run([str(args.cpp.resolve()), args.contract, directory], env=env, cwd=directory, check=True, timeout=45)
    print("Context logger assembly passed: " + args.contract)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
