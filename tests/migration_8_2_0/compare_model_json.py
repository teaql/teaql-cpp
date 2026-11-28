#!/usr/bin/env python3
"""Compare public model-owned JSON probe results without weakening errors or types."""

import argparse
import json
import math
from pathlib import Path
import subprocess
import sys


class ContractError(ValueError):
    pass


def checked_json(text):
    def pairs(items):
        value = {}
        for key, item in items:
            if key in value:
                raise ContractError("Duplicate object member in harness input/output")
            value[key] = item
        return value

    def constant(_value):
        raise ContractError("Non-finite constant in harness input/output")

    def floating(value):
        number = float(value)
        if not math.isfinite(number):
            raise ContractError("Non-finite number in harness input/output")
        return number

    try:
        return json.loads(text, object_pairs_hook=pairs, parse_constant=constant, parse_float=floating)
    except json.JSONDecodeError as failure:
        raise ContractError("Malformed harness JSON") from failure


def validate_cases(document):
    if not isinstance(document, dict) or document.get("schema") != "teaql.cpp.model_json_corpus.v1":
        raise ContractError("Unknown model JSON corpus schema")
    cases = document.get("cases")
    if not isinstance(cases, list) or not cases:
        raise ContractError("A nonempty case list is required")
    names = set()
    for case in cases:
        if not isinstance(case, dict) or set(case) != {"name", "entity", "profile", "payload"}:
            raise ContractError("Invalid model JSON case shape")
        name = case["name"]
        if not isinstance(name, str) or not name.strip() or name in names:
            raise ContractError("Every model JSON case needs a unique nonempty name")
        names.add(name)
        if case["entity"] not in ("WireProbe", "WireRoot"):
            raise ContractError("Unknown model JSON fixture entity")
        if case["profile"] not in ("camel", "snake", "pascal"):
            raise ContractError("Unknown model JSON naming profile")
        if not isinstance(case["payload"], str):
            raise ContractError("Payload must retain its original JSON text")
    return cases


def validate_output(value):
    if not isinstance(value, dict) or type(value.get("ok")) is not bool:
        raise ContractError("A probe response needs an explicit Boolean outcome")
    member = "value" if value["ok"] else "error"
    if set(value) != {"ok", member}:
        raise ContractError("Unexpected probe response members")
    if value["ok"]:
        if not isinstance(value["value"], dict):
            raise ContractError("A single-entity probe must return a JSON object")
    else:
        error = value["error"]
        required = {"code", "location", "instancePath"}
        if not isinstance(error, dict) or set(error) not in (required, required | {"expectedKind"}):
            raise ContractError("Invalid structured wire error")
        if not isinstance(error["code"], str) or not error["code"].startswith("WIRE_"):
            raise ContractError("Invalid wire error code")
        if not isinstance(error["location"], list) or not isinstance(error["instancePath"], str):
            raise ContractError("Invalid wire error location")
        for segment in error["location"]:
            if not isinstance(segment, dict):
                raise ContractError("Invalid wire location segment")
            if segment.get("kind") == "property":
                if set(segment) != {"kind", "name"} or not isinstance(segment["name"], str):
                    raise ContractError("Invalid wire property location")
            elif segment.get("kind") == "index":
                if set(segment) != {"kind", "index"} or type(segment["index"]) is not int or segment["index"] < 0:
                    raise ContractError("Invalid wire index location")
            else:
                raise ContractError("Unknown wire location segment")
        if "expectedKind" in error and not isinstance(error["expectedKind"], str):
            raise ContractError("Invalid expected kind")
    return value


def equivalent(first, second):
    if type(first) is not type(second):
        return False
    if isinstance(first, dict):
        return first.keys() == second.keys() and all(equivalent(first[key], second[key]) for key in first)
    if isinstance(first, list):
        return len(first) == len(second) and all(equivalent(a, b) for a, b in zip(first, second))
    if isinstance(first, float):
        return math.isfinite(first) and math.isfinite(second) and first == second and (
            first != 0 or math.copysign(1, first) == math.copysign(1, second)
        )
    return first == second


def run_probe(command, cases):
    payload = "".join(json.dumps({key: case[key] for key in ("entity", "profile", "payload")}) + "\n" for case in cases)
    result = subprocess.run(command, input=payload, text=True, capture_output=True, timeout=60)
    if result.returncode:
        raise ContractError(f"Probe failed with exit {result.returncode}: {result.stderr[-2000:]}")
    lines = result.stdout.splitlines()
    if len(lines) != len(cases):
        raise ContractError("Probe response count differs from the input corpus")
    return [validate_output(checked_json(line)) for line in lines]


def compare(cases, original, candidate):
    if len(original) != len(cases) or len(candidate) != len(cases):
        raise ContractError("Missing probe responses")
    outcomes = []
    for case, expected, actual in zip(cases, original, candidate):
        validate_output(expected)
        validate_output(actual)
        outcomes.append({"name": case["name"], "equal": equivalent(expected, actual), "original": expected, "candidate": actual})
    return outcomes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cases", type=Path, default=Path(__file__).with_name("model_json_corpus.json"))
    parser.add_argument("--rust", type=Path, required=True)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--record", type=Path)
    arguments = parser.parse_args()
    cases = validate_cases(checked_json(arguments.cases.read_text()))
    outcomes = compare(cases, run_probe([str(arguments.rust.resolve())], cases), run_probe([str(arguments.cpp.resolve()), "probe"], cases))
    if arguments.record:
        arguments.record.write_text(json.dumps(outcomes, ensure_ascii=True, indent=2) + "\n")
    failures = [outcome for outcome in outcomes if not outcome["equal"]]
    for failure in failures[:20]:
        print(json.dumps(failure, ensure_ascii=True), file=sys.stderr)
    print(f"Model-owned JSON comparisons: {len(outcomes) - len(failures)}/{len(outcomes)}")
    return 1 if failures else 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ContractError, OSError, subprocess.TimeoutExpired) as failure:
        print(f"Model JSON comparison rejected: {failure}", file=sys.stderr)
        raise SystemExit(1)
