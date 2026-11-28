#!/usr/bin/env python3
"""Reject false-positive profile receipts under ordinary and optimized Python."""
import argparse
import copy
from pathlib import Path
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

from run_helper_membership_profile import validate_tests
from run_runtime_helper_original import validate_log


def main():
    valid_log = '\n'.join(f'test requested_list_count_tests::case_{index} ... ok' for index in range(7))
    valid_log += '\ntest result: ok. 7 passed; 0 failed; 0 ignored; 0 measured; 0 filtered out;\n'
    if len(validate_log(valid_log, 0)) != 7:
        raise RuntimeError('Valid original test admission failed')
    for source, code in [(valid_log, 1), (valid_log.replace('7 passed', '6 passed'), 0),
                         (valid_log.replace('0 ignored', '1 ignored'), 0),
                         (valid_log.replace('case_1', 'case_0'), 0),
                         (valid_log.replace('case_1 ... ok', 'case_1 ... ignored'), 0)]:
        try:
            validate_log(source, code)
        except RuntimeError:
            continue
        raise RuntimeError('Corrupted original test result was accepted')
    profile = {"count": 2, "selection": "^contract_(one|two)$"}
    valid = ET.Element("testsuite")
    for name in ["contract_one", "contract_two"]:
        ET.SubElement(valid, "testcase", name=name, status="run")
    corrupt = []
    for element in ["failure", "error", "skipped"]:
        bad = copy.deepcopy(valid)
        ET.SubElement(bad[0], element)
        corrupt.append(bad)
    for mode in ["missing", "duplicate", "foreign", "status", "missing_name"]:
        bad = copy.deepcopy(valid)
        if mode == "missing":
            bad.remove(bad[1])
        elif mode == "duplicate":
            bad[1].set("name", "contract_one")
        elif mode == "foreign":
            bad[0].set("name", "unrelated_test")
        elif mode == "status":
            bad[0].set("status", "notrun")
        else:
            del bad[0].attrib["name"]
        corrupt.append(bad)
    with tempfile.TemporaryDirectory(prefix="teaql_runtime_helper_profile_controls_") as directory:
        path = Path(directory) / "receipt.xml"
        ET.ElementTree(valid).write(path)
        if len(validate_tests(path, profile)) != 2:
            raise RuntimeError("Valid imported profile admission failed")
        for bad in corrupt:
            ET.ElementTree(bad).write(path)
            try:
                validate_tests(path, profile)
            except RuntimeError:
                continue
            raise RuntimeError("Corrupted profile receipt was accepted")
    runner = Path(__file__).with_name("run_helper_membership_profile.py")
    flags = ["-O"] if sys.flags.optimize else []
    rejected = subprocess.run([sys.executable, *flags, str(runner), "unknown_profile"], capture_output=True, text=True)
    if rejected.returncode != 2 or "invalid choice" not in rejected.stderr:
        raise RuntimeError("Unknown CLI profiles must fail before build invocation")
    print(f"Validated profile admission and {len(corrupt) + 1} corruption/CLI controls")


if __name__ == "__main__":
    main()
