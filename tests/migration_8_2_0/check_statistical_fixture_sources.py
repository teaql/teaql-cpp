"""Check exact acceptance of the statistical fixture/guard source transition."""

import argparse
import json
from pathlib import Path

import statistical_fixture_sources as contract


def check():
    fixture = contract.expected_fixture()
    guard = contract.expected_guard()
    checksum = contract.predecessor()["files"][contract.FIXTURE]["sha256"]
    contract.validate_source(fixture, checksum)
    contract.validate_guard(guard)
    refusals = 0
    for body in (None, fixture.decode(), b"", fixture + b"\n", fixture[:-1],
                 fixture.replace(b'.project_expr("sort_key",', b'.project_expr("other",', 1),
                 fixture.replace(b"number + 3, number + 3", b"number + 4, number + 3", 1),
                 contract.predecessor()["files"][contract.FIXTURE]["source"].encode()):
        try:
            contract.validate_source(body, checksum)
        except (ValueError, RuntimeError):
            refusals += 1
        else:
            raise RuntimeError("Statistical fixture source corruption was admitted")
    for body in (None, guard.decode(), b"", guard + b"\n", guard[:-1],
                 guard.replace(b"elif name == STATISTICAL_FIXTURE:", b"elif True:", 1)):
        try:
            contract.validate_guard(body)
        except (ValueError, RuntimeError):
            refusals += 1
        else:
            raise RuntimeError("Statistical source guard corruption was admitted")
    for previous in (None, "", "0" * 64):
        try:
            contract.validate_source(fixture, previous)
        except (ValueError, RuntimeError):
            refusals += 1
        else:
            raise RuntimeError("An unqualified source predecessor was admitted")
    return {"complete": True, "positive_decisions": 2, "corruptions_rejected": refusals,
            "production_changed": False, "historical_evidence_changed": False}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    report = check()
    if args.output:
        args.output.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report))
