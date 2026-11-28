#!/usr/bin/env python3
"""Replay retained LogManager behavior with explicit current Context bootstrap."""
import argparse
import copy
import hashlib
from pathlib import Path
import sys
import subprocess
import tempfile

from runtime_logging_context_contract import ROOT, ContractError, checked_json
from runtime_logging_legacy_bootstrap_controls import ORIGINAL, CANDIDATE, REGISTRATION, HELPER, validate_transition

sys.path.insert(0, str(ROOT / "scripts"))
from logging_cli_source_binding_5_0_6 import Validator

CONTRACT = ROOT / "tests/parity/logging_cli_contract_5_0_6.json"
CONTRACT_SHA256 = "6ee9ca115211a1386953e719c03ecf788b3af0bb61490c36e39d865b0ed1211f"


def manager_contract(contents):
    if hashlib.sha256(contents).hexdigest() != CONTRACT_SHA256:
        raise ContractError("The retained complete logging contract changed")
    contract = copy.deepcopy(checked_json(contents.decode("utf-8")))
    contract["comparisons"] = {"log_manager": contract["comparisons"]["log_manager"]}
    del contract["support_files"]["tests/parity/audit_event_probe.cpp"]
    return contract


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp-build-dir", type=Path, required=True)
    parser.add_argument("--contracts", type=Path, default=CONTRACT)
    parser.add_argument("--controls", action="store_true")
    args = parser.parse_args()
    contract = manager_contract(args.contracts.read_bytes())
    validate_transition(ORIGINAL.read_text(), CANDIDATE.read_text(), REGISTRATION.read_text(), HELPER.read_text())
    # The original complete gate also binds the pre-migration AuditEvent probe.
    # Keep it unchanged. This separate replay qualifies LogManager only, using
    # every original LogManager input, output, source receipt and support check.
    validator = Validator(contract)
    validator.validate_files()
    validator.validate_corpus("log_manager")
    result = validator.validate_native(args.cpp_build_dir.resolve())
    if result["log_manager"]["observations"] != 94 or result["log_manager"]["exact_equalities"] != 94:
        raise ContractError("All retained LogManager observations must match")
    if args.controls:
        for bad in [b"{}", CONTRACT.read_bytes() + b" ", b"invalid"]:
            try:
                manager_contract(bad)
            except ContractError:
                pass
            else:
                raise ContractError("An altered retained contract was admitted")
        with tempfile.TemporaryDirectory(prefix="teaql_legacy_manager_controls_") as directory:
            path = Path(directory) / "corrupt.json"
            path.write_text("{}")
            flags = ["-O"] if sys.flags.optimize else []
            control = subprocess.run([sys.executable, *flags, str(Path(__file__).resolve()),
                "--cpp-build-dir", str(Path(directory) / "never_execute"), "--contracts", str(path)], capture_output=True, text=True)
            if control.returncode == 0 or "complete logging contract changed" not in control.stderr:
                raise ContractError("The CLI must reject corruption before candidate execution")
    print("Current bootstrap / retained LogManager observations: 94/94; complete historical logging gate remains separate")


if __name__ == "__main__":
    try:
        main()
    except (ContractError, OSError, ValueError, RuntimeError) as error:
        raise SystemExit(str(error)) from error
