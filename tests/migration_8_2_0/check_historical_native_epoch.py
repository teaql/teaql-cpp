"""Qualify complete historical native admission, relocation and refusal boundaries."""

import argparse
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile


PROGRAM = Path(__file__).with_name("historical_native_epoch.py")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--record", type=Path)
    args = parser.parse_args(argv)
    require(args.record is None or not args.record.exists(), "Preserve previous controls")
    spec = importlib.util.spec_from_file_location("historical_native_epoch_contract", PROGRAM)
    contract = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(contract)
    all_checks = contract.admit()
    require(all_checks["verified_historical_tests"] == 289
            and all_checks["original_complete_native_tests"] == 1103
            and all_checks["current_cpp_runtime_executed"] is False
            and all_checks["current_imported_runtime_executed"] is False,
            "Historical evidence was confused with current runtime execution")
    names = sorted(contract.qualified_epoch())
    require(contract.admit(names[0])["verified_historical_tests"] == 1,
            "A qualified original native selection was rejected")
    refused = []

    def reject(name, action):
        try:
            action()
        except (ValueError, KeyError, TypeError, FileNotFoundError):
            refused.append(name)
        else:
            raise ValueError("Historical native admission accepted " + name)

    for name in ["generated_api_type_errors", "deferred_resource_replacement_contracts",
                 "original_runtime_file_log_privacy_contracts",
                 "migration_8_2_0_isolated_tests_ordinary_registration",
                 "module_context_defaults_rust_parity", "unregistered_check"]:
        reject("foreign_scope_" + name, lambda name=name: contract.admit(name))

    cli_results = []
    with tempfile.TemporaryDirectory(prefix="teaql_historical_native_epoch_") as name:
        owned = Path(name)
        for relative in [contract.TERMINAL, contract.SNAPSHOT, contract.REVIEW]:
            target = owned / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes((contract.ROOT / relative).read_bytes())
        require(contract.admit(root=owned) == all_checks,
                "Exact relocated original evidence changed meaning")
        for relative in [contract.TERMINAL, contract.SNAPSHOT, contract.REVIEW]:
            target = owned / relative
            original = target.read_bytes()
            target.unlink()
            reject(relative + "_missing", lambda: contract.admit(root=owned))
            target.write_bytes(original + b"\n")
            reject(relative + "_changed_bytes", lambda: contract.admit(root=owned))
            target.unlink()
            alternate = owned / "alternate_input"
            alternate.write_bytes(original)
            target.symlink_to(alternate)
            reject(relative + "_aliased", lambda: contract.admit(root=owned))
            target.unlink()
            alternate.unlink()
            target.write_bytes(original)
        flags = ["-B"] + (["-O"] if sys.flags.optimize else [])
        for label, arguments, accepted in [
                ("original_selection", ["--check-test", names[0]], True),
                ("current_refused", ["--check-test", "deferred_resource_replacement_contracts"], False),
                ("cmake_roles", ["--emit-cmake"], True)]:
            command = [sys.executable, *flags, str(PROGRAM), "--root", str(owned), *arguments]
            result = subprocess.run(command, text=True, capture_output=True, timeout=30)
            require((result.returncode == 0) is accepted,
                    "Unexpected actual epoch CLI result: " + label + " " + result.stderr)
            if label == "original_selection":
                require(json.loads(result.stdout) == contract.admit(names[0]),
                        "CLI selected another original responsibility")
            elif label == "cmake_roles":
                require(result.stdout == "set(teaql_historical_epoch_native_tests\n    "
                        + "\n    ".join(names) + "\n)\n",
                        "CMake output changed the qualified native responsibility set")
            cli_results.append({"name": label, "command": command,
                                "exit_code": result.returncode, "accepted": accepted})
        terminal = owned / contract.TERMINAL
        terminal.unlink()
        command = [sys.executable, *flags, str(PROGRAM), "--root", str(owned)]
        result = subprocess.run(command, text=True, capture_output=True, timeout=30)
        require(result.returncode != 0, "CLI admitted a missing original execution")
        cli_results.append({"name": "missing_epoch", "command": command,
                            "exit_code": result.returncode, "accepted": False})
        removed = sum(path.stat().st_size for path in owned.rglob("*") if path.is_file())
    require(not owned.exists(), "Owned epoch control directory was retained")
    result = {"complete": True, "positive_admission_decisions": 3,
              "refusals": refused, "actual_cli_decisions": cli_results,
              "optimized": bool(sys.flags.optimize), "current_runtime_execution": False,
              "owned_output_bytes_removed": removed, "owned_directory_removed": True,
              "whole_goal_complete": False}
    if args.record:
        with args.record.open("x") as output:
            json.dump(result, output, indent=2)
            output.write("\n")
    print("Historical native epoch: 3 valid admissions,", len(refused),
          "refusals and 4 actual CLI decisions passed")
    return result


if __name__ == "__main__":
    main()
