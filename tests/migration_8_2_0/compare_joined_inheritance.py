#!/usr/bin/env python3
"""Compare joined metadata, SQLite schema, typed reads and canonical ID routing."""
import argparse
import json
from pathlib import Path
import subprocess

import joined_inheritance_contract as c


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--expected", type=Path, required=True)
    args = parser.parse_args()
    cases = c.validate_corpus(c.strict_json(c.CORPUS.read_text()))
    expected = c.validate_expected(c.strict_json(args.expected.read_text()), cases)
    actual = c.observe(args.cpp, cases)
    mismatches = [case["name"] for case, left, right in zip(cases, expected, actual) if not c.same(left, right)]
    c.require(not mismatches, "Joined inheritance mismatches: " + ", ".join(mismatches))
    print(json.dumps({"matched": len(cases), "total": len(cases), "comparison": "exact_metadata_sql_schema_rows_ids_and_privacy"}))


if __name__ == "__main__":
    try:
        main()
    except (c.ContractError, OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit("Joined inheritance rejected: " + str(error)) from error
