#!/usr/bin/env python3
"""Bind the legacy logger probe to its unchanged body and explicit new bootstrap."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile

from runtime_logging_context_contract import HERE, ROOT, ContractError

ORIGINAL = ROOT / "tests/parity/log_manager_probe.cpp"
CANDIDATE = HERE / "legacy_log_manager_probe.cpp"
REGISTRATION = ROOT / "tests/CMakeLists.txt"
HELPER = ROOT / "tests/support/runtime_logging_fixture.hpp"
ORIGINAL_SHA256 = "b7a8a1c9c6076857a2709c0a3c0616804d23c56ad8ce671038354ed86a948f18"
HELPER_SHA256 = "5c7519f0d248055aa8a9b4204af6da12a7e93b94e0c477e1ebb51f496d6b9da9"


def validate_transition(original, candidate, registration, helper):
    if hashlib.sha256(original.encode()).hexdigest() != ORIGINAL_SHA256:
        raise ContractError("The historical log-manager observer must remain unchanged")
    expected = '#include "../support/runtime_logging_fixture.hpp"\n' + original
    expected = expected.replace('#include "fixture_value.hpp"', '#include "../parity/fixture_value.hpp"')
    expected = expected.replace("    GlobalContext global;", "    GlobalContext global;\n    test::RuntimeLoggingFixture logging_fixture(global);")
    expected = expected.replace("global.make_user_context()", "logging_fixture.make_user_context()")
    if candidate != expected:
        raise ContractError("The active legacy observer may change only its trusted Context bootstrap")
    target = "add_executable(teaql_log_manager_probe "
    expected_target = target + "tests/migration_8_2_0/legacy_log_manager_probe.cpp)"
    if registration.count(target) != 1 or expected_target not in registration:
        raise ContractError("The installed legacy comparison must compile the qualified observer")
    if hashlib.sha256(helper.encode()).hexdigest() != HELPER_SHA256:
        raise ContractError("The trusted fixture must match its qualified implementation")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--candidate", type=Path, default=CANDIDATE)
    parser.add_argument("--controls", action="store_true")
    args = parser.parse_args()
    values = [ORIGINAL.read_text(), args.candidate.read_text(), REGISTRATION.read_text(), HELPER.read_text()]
    validate_transition(*values)
    if args.controls:
        for index in range(len(values)):
            corrupt = values.copy()
            corrupt[index] = corrupt[index].replace("GlobalContext", "AlteredContext") if index in {0, 1, 3} else ""
            try:
                validate_transition(*corrupt)
            except ContractError:
                pass
            else:
                raise ContractError("A corrupted bootstrap/source registration was admitted")
        with tempfile.TemporaryDirectory(prefix="teaql_legacy_logger_control_") as directory:
            candidate = Path(directory) / "corrupt.cpp"
            candidate.write_text("corrupted observer\n")
            flags = ["-O"] if sys.flags.optimize else []
            result = subprocess.run([sys.executable, *flags, str(Path(__file__).resolve()),
                                     "--candidate", str(candidate)], capture_output=True, text=True)
            if result.returncode == 0 or "trusted Context bootstrap" not in result.stderr:
                raise ContractError("The CLI must reject a changed observer body")
    print("Verified the unchanged historical observer, active bootstrap, registration and fixture" +
          ("; four corruption controls and one CLI rejection" if args.controls else ""))


if __name__ == "__main__":
    try:
        main()
    except (ContractError, OSError, ValueError) as error:
        raise SystemExit(str(error)) from error
