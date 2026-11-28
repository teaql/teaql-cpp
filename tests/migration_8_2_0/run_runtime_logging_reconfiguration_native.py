#!/usr/bin/env python3
"""Own native reconfiguration fixtures and reap the test before cleanup."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--contract", choices=["ownership", "growth_overlap", "thread", "text_nul", "mutation_overlap"], required=True)
    args = parser.parse_args()
    env = os.environ.copy()
    for key in ["TEAQL_DOMAIN", "TEAQL_LOG_FORMAT", "TEAQL_LOG_ENDPOINT", "TEAQL_LOG_MAX_SIZE", "TEAQL_LOG_MAX_FILES"]:
        env.pop(key, None)
    env["TEAQL_LOG_ENDPOINT"] = "default_context.log"
    with tempfile.TemporaryDirectory(prefix="teaql_logger_reconfiguration_native_" + args.contract + "_") as directory:
        subprocess.run([str(args.cpp.resolve()), args.contract, directory],
                       cwd=directory, env=env, check=True, timeout=40)
    print("Native reconfiguration passed: " + args.contract)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
