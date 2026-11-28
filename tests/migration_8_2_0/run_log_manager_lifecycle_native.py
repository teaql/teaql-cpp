#!/usr/bin/env python3
"""Execute current LogManager lifetime checks with owned outputs and exact exits."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

from compare_model_json import ContractError

CONTRACTS = ("warning", "domains", "quiescence", "global_cold", "scope_rejection",
             "threads", "dead_resource", "file_failure", "warning_failure",
             "reentrant_audit", "reentrant_sql", "reentrant_sensitive_audit",
             "reentrant_sensitive_sql", "reentrant_warning", "reentrant_global", "reentrant_field")
ENVIRONMENT_KEYS = ("TEAQL_DOMAIN", "TEAQL_LOG_ENDPOINT", "TEAQL_LOG_FORMAT",
    "TEAQL_LOG_MAX_SIZE", "TEAQL_LOG_MAX_FILES", "TEAQL_AUDIT_LOG", "TEAQL_SQL_LOG",
    "TEAQL_TOOL_LOG", "TEAQL_AUDIT_LOG_ENTITIES", "TEAQL_SQL_LOG_TABLES",
    "TEAQL_TOOL_LOG_FOCUS", "TEAQL_TRACE_MODE", "TEAQL_TRACE_OFF_ACK",
    "TEAQL_SQL_DEBUG_ENDPOINT", "TEAQL_AUDIT_DEBUG_ENDPOINT", "TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS")


def validate_contract(value):
    if type(value) is not str or value not in CONTRACTS:
        raise ContractError("An exact current LogManager lifecycle contract is required")
    return value


def validate_completion(contract, code, stdout, stderr):
    validate_contract(contract)
    if type(code) is not int or type(stdout) is not str or type(stderr) is not str:
        raise ContractError("Malformed lifecycle process outcome")
    if any(value in stdout+stderr for value in ["AddressSanitizer", "UndefinedBehaviorSanitizer", "runtime error:",
                                         "PRIVATE-LIFECYCLE-BUSINESS", "SECRET"]):
        raise ContractError("Lifecycle diagnostics contain a sanitizer failure or private fixture data")
    marker = "TEAQL_LOG_MANAGER_LIFECYCLE_OK " + contract + "\n"
    if contract.startswith("reentrant_"):
        if (code != 86 or stderr.count("TEAQL_LOG_CLOSE_REJECTED\n") != 1
                or stderr.split("\n").count("TEAQL_LOG_CLOSE_REJECTED") != 1
                or "TEAQL_LOG_CLOSE_RETURNED" in stdout+stderr
                or "TEAQL_LOG_MANAGER_LIFECYCLE_OK " in stdout):
            raise ContractError("The controlled writer must reject closure before reclamation")
    elif (code != 0 or stdout.count(marker) != 1 or not stdout.endswith(marker)
            or stdout.split("\n").count(marker.rstrip("\n")) != 1):
        raise ContractError("The lifecycle contract did not finish successfully")


def run_contract(executable, contract):
    validate_contract(contract)
    executable = Path(executable).resolve()
    if not executable.is_file() or not os.access(executable, os.X_OK):
        raise ContractError("A completed executable lifecycle fixture is required")
    environment = dict(os.environ)
    for key in ENVIRONMENT_KEYS:
        environment.pop(key, None)
    environment.update(TEAQL_LOG_ENDPOINT="runtime.log", TEAQL_LOG_FORMAT="json")
    report = {"contract": contract, "candidate_sha256": hashlib.sha256(executable.read_bytes()).hexdigest(),
              "passed": False, "whole_stage_complete": False}
    owned = None
    try:
        with tempfile.TemporaryDirectory(prefix="teaql_log_manager_lifecycle_") as directory:
            owned = Path(directory)
            report["owned_directory"] = str(owned)
            result = subprocess.run([str(executable), contract, directory], cwd=owned, env=environment,
                                    capture_output=True, text=True, timeout=45)
            report.update(exit_code=result.returncode, stdout=result.stdout, stderr=result.stderr)
            report["outputs"] = {str(path.relative_to(owned)): {"sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
                "bytes": path.stat().st_size} for path in sorted(owned.rglob("*")) if path.is_file() and not path.is_symlink()}
            try:
                validate_completion(contract, result.returncode, result.stdout, result.stderr)
                report["passed"] = True
            except ContractError as error:
                report["error"] = str(error)
    finally:
        report["owned_directory_removed"] = owned is None or not owned.exists()
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--contract", choices=CONTRACTS, required=True)
    parser.add_argument("--report", type=Path)
    args = parser.parse_args()
    if args.report is not None and args.report.exists():
        raise ContractError("Do not replace retained lifecycle evidence")
    report = run_contract(args.cpp, args.contract)
    if not report["owned_directory_removed"]:
        raise ContractError("The owned lifecycle directory was not reclaimed")
    if args.report is not None:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2, ensure_ascii=False)+"\n")
    print(json.dumps({"contract": args.contract, "passed": report["passed"],
                      "exit_code": report["exit_code"], "owned_directory_removed": True}))
    return int(not report["passed"])


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit(str(error)) from error
