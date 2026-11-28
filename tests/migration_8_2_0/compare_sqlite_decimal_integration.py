#!/usr/bin/env python3
"""Compare Decimal SQL, schema and typed execution against locked Rust 8.2.0."""
import argparse
import json
from pathlib import Path
import subprocess

import sqlite_decimal_integration_contract as c


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    expected = c.validate_expected(c.strict_json(args.expected.read_text()), cases)
    actual = c.observe(args.cpp, cases)
    mismatches = [case["name"] for case, left, right in zip(cases, expected, actual) if not c.same(left, right)]
    c.require(not mismatches, "SQLite Decimal integration mismatches: " + ", ".join(mismatches))
    print(json.dumps({"matched": len(cases), "total": len(cases),
                      "comparison": "exact_sql_bindings_schema_and_typed_rows"}))


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (c.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("SQLite Decimal integration rejected: " + str(error)) from error
