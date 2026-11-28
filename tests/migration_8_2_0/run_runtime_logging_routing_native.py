#!/usr/bin/env python3
"""Own routing destinations and verify native callback-close rejection."""
import argparse
import os
from pathlib import Path
import signal
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--contract", choices=["sql", "diagnostics", "diagnostic_close", "audit", "failure", "copies", "local_scope"], required=True)
    args = parser.parse_args()
    environment = os.environ.copy()
    for key in ["TEAQL_DOMAIN", "TEAQL_LOG_FORMAT", "TEAQL_LOG_ENDPOINT", "TEAQL_LOG_MAX_SIZE", "TEAQL_LOG_MAX_FILES", "TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS", "TEAQL_SQL_DEBUG_ENDPOINT", "TEAQL_AUDIT_DEBUG_ENDPOINT", "TEAQL_SQL_LOG", "TEAQL_AUDIT_LOG", "TEAQL_SQL_LOG_TABLES", "TEAQL_AUDIT_LOG_ENTITIES"]:
        environment.pop(key, None)
    environment["TEAQL_LOG_ENDPOINT"] = "off"
    with tempfile.TemporaryDirectory(prefix="teaql_log_routing_native_" + args.contract + "_") as directory:
        completed = subprocess.run([str(args.cpp.resolve()), args.contract, directory], cwd=directory,
                                   env=environment, capture_output=True, text=True, timeout=45)
    if args.contract == "diagnostic_close":
        if completed.returncode != -signal.SIGABRT:
            raise RuntimeError("Closing the active diagnostic Context must be rejected before memory reclamation: " + completed.stderr[-1000:])
    elif completed.returncode:
        raise RuntimeError("Routing contract failed: " + completed.stderr[-1800:])
    if "AddressSanitizer" in completed.stderr or "runtime error:" in completed.stderr:
        raise RuntimeError("The routing contract reported a sanitizer failure: " + completed.stderr[-1800:])
    print("Context log routing passed: " + args.contract)


if __name__ == "__main__":
    main()
