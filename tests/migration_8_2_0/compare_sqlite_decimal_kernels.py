#!/usr/bin/env python3
"""Compare exact Decimal TEXT/results against the locked provider."""
import argparse
import json
from pathlib import Path
import subprocess

import sqlite_decimal_kernels_contract as c


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    expected = c.validate_expected(c.strict_json(args.expected.read_text()), cases)
    actual = c.observe(args.cpp, cases)
    mismatches = [case["name"] for case, left, right in zip(cases, expected, actual) if not c.same(left, right)]
    c.require(not mismatches, "SQLite kernel mismatches: " + ", ".join(mismatches))
    print(json.dumps({"matched": len(cases), "total": len(cases), "comparison": "exact_decimal_text_and_scale"}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("SQLite decimal kernels rejected: " + str(error)) from error
