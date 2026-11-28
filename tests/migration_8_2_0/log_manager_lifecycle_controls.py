#!/usr/bin/env python3
"""Reject malformed lifetime outcomes and qualify owned fixture forwarding."""
import contextlib
import importlib.util
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from unittest.mock import patch

import run_log_manager_lifecycle_native as c


def rejects(callback):
    try:
        callback()
    except c.ContractError:
        return
    raise RuntimeError("An invalid lifecycle acceptance input was admitted")


def main():
    spec = importlib.util.spec_from_file_location("lifecycle_runner_imported", Path(c.__file__))
    imported = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(imported)
    good = ("warning", 0, "TEAQL_LOG_MANAGER_LIFECYCLE_OK warning\n", "")
    stopped = ("reentrant_audit", 86, "", "TEAQL_LOG_CLOSE_REJECTED\n")
    bad_names = [None, True, 1, "", "invented", "../warning", "WARNING"]
    bad_results = [("warning", False, good[2], ""), ("warning", 1, good[2], ""),
        ("warning", 0, good[2]+good[2], ""), ("warning", 0, good[2].rstrip("\n"), ""),
        ("warning", 0, good[2], "AddressSanitizer"), ("warning", 0, good[2], "runtime error: invalid"),
        ("warning", 0, good[2], "PRIVATE-LIFECYCLE-BUSINESS"), ("warning", 0, None, ""),
        ("reentrant_audit", 0, "", stopped[3]), ("reentrant_audit", 87, "", stopped[3]),
        ("reentrant_audit", 86, "", ""), ("reentrant_audit", 86, "", stopped[3]+stopped[3]),
        ("reentrant_audit", 86, "", stopped[3]+"TEAQL_LOG_CLOSE_RETURNED\n"),
        ("reentrant_audit", 86, "", stopped[3]+"UndefinedBehaviorSanitizer"),
        ("reentrant_audit", 86, "", stopped[3].rstrip("\n")),
        ("reentrant_audit", 86, "TEAQL_LOG_MANAGER_LIFECYCLE_OK reentrant_audit\n", stopped[3]),
        ("warning", 0, "prefix"+good[2], ""),
        ("reentrant_audit", 86, "", "prefix"+stopped[3]),
        ("warning", 0, "AddressSanitizer\n"+good[2], ""),
        ("reentrant_audit", 86, "TEAQL_LOG_MANAGER_LIFECYCLE_OK warning\n", stopped[3]),
        ("warning", 0, good[2], "SECRET")]
    for module in [c, imported]:
        for name in c.CONTRACTS:
            module.validate_contract(name)
        module.validate_completion(*good)
        module.validate_completion(*stopped)
        for name in bad_names:
            rejects(lambda: module.validate_contract(name))
        for result in bad_results:
            rejects(lambda: module.validate_completion(*result))
    with tempfile.TemporaryDirectory(prefix="teaql_log_manager_lifecycle_controls_") as directory:
        owned = Path(directory)
        marker = owned/"executed.json"
        candidate = owned/"candidate"
        candidate.write_text("#!/usr/bin/env python3\nimport json,os,sys\nfrom pathlib import Path\n"
            "Path("+repr(str(marker))+").write_text(json.dumps({'args':sys.argv[1:],'cwd':os.getcwd(),'endpoint':os.environ.get('TEAQL_LOG_ENDPOINT')}))\n"
            "print('TEAQL_LOG_MANAGER_LIFECYCLE_OK '+sys.argv[1])\n")
        candidate.chmod(0o700)
        flags = ["-O"] if sys.flags.optimize else []
        for module in [c, imported]:
            rejects(lambda: module.run_contract(candidate, "invented"))
        command = [sys.executable, *flags, str(Path(c.__file__)), "--cpp", str(candidate),
                   "--contract", "invented", "--report", str(owned/"invalid.json")]
        result = subprocess.run(command, capture_output=True, text=True)
        if result.returncode != 2 or "invalid choice" not in result.stderr or marker.exists() or (owned/"invalid.json").exists():
            raise RuntimeError("The invalid lifecycle CLI executed or published evidence")
        for module in [c, imported]:
            valid = module.run_contract(candidate, "warning")
            forwarded = json.loads(marker.read_text())
            if (not valid["passed"] or not valid["owned_directory_removed"]
                    or forwarded["args"] != ["warning", forwarded["cwd"]]
                    or forwarded["endpoint"] != "runtime.log" or Path(forwarded["cwd"]).exists()):
                raise RuntimeError("Imported lifecycle forwarding or owned cleanup failed")
        report = owned/"valid.json"
        command = [sys.executable, *flags, str(Path(c.__file__)), "--cpp", str(candidate),
                   "--contract", "warning", "--report", str(report)]
        valid = subprocess.run(command, capture_output=True, text=True)
        if valid.returncode != 0 or not json.loads(report.read_text())["passed"]:
            raise RuntimeError("Valid lifecycle CLI failed")
        before = marker.read_bytes()
        rejected_existing = subprocess.run(command, capture_output=True, text=True)
        if rejected_existing.returncode == 0 or marker.read_bytes() != before:
            raise RuntimeError("Existing lifecycle evidence was overwritten after execution")
        with patch.object(sys, "argv", command[2 if flags else 1:]):
            with contextlib.redirect_stdout(io.StringIO()):
                rejects(imported.main)
    print(json.dumps({"optimized": sys.flags.optimize, "invalid_contracts": len(bad_names),
        "invalid_outcomes": len(bad_results), "direct_and_imported_helpers": True,
        "invalid_cli_before_execution": True, "valid_cli_forwarding": True,
        "existing_evidence_preserved": True, "owned_controls_removed": not owned.exists()}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, RuntimeError) as error:
        raise SystemExit(str(error)) from error
