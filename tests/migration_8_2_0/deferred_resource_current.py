"""Check current request-local resource selection and complete retained business results."""

import argparse
import gzip
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[2]
PARITY = ROOT / "tests/parity"
LEGACY = PARITY / "verify_deferred_resource_replacement_hardened_5_0_6.py"
LEGACY_SHA256 = "39f194b7407134fa2166a54f2dd90b3767e42c1593163efd59e8b481bae426db"
BASELINE = "fe82a18982415f1746df9a2cf7c42f5e9abdc6d3"
CORPUS = PARITY / "deferred_facet_page_5_0_6_cases.json.gz"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def strict_json(text):
    def unique(pairs):
        result = {}
        for key, value in pairs:
            require(key not in result, "Duplicate JSON member: " + key)
            result[key] = value
        return result

    def invalid_constant(value):
        raise ValueError("Non-finite JSON value: " + value)

    return json.loads(text, object_pairs_hook=unique, parse_constant=invalid_constant)


def canonical(value):
    return json.dumps(value, sort_keys=True, ensure_ascii=False, allow_nan=False,
                      separators=(",", ":"))


def reference_inputs():
    require(hashlib.sha256(LEGACY.read_bytes()).hexdigest() == LEGACY_SHA256,
            "Preserve the complete historical case factory and validator")
    sys.path.insert(0, str(PARITY))
    try:
        spec = importlib.util.spec_from_file_location("retained_resource_cases", LEGACY)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        cases = module.cases()
    finally:
        sys.path.pop(0)
    require(type(cases) is list and len(cases) == 143,
            "Require all 143 retained resource cases")
    corpus = strict_json(gzip.decompress(CORPUS.read_bytes()))
    lock = strict_json((ROOT / "upstream.lock.json").read_bytes())
    require(corpus["baseline"] == lock["commit"] == BASELINE,
            "The unchanged-data business reference must retain its original baseline")
    reference = {}
    for row in corpus["cases"]:
        case = row["input"]
        if (case["gate"] == "none" and case["action"] == "resume"
                and case["offset"] == 0 and case["limit"] == 1
                and case["include_all"] is True):
            key = (case["mode"], case["optimization"])
            require(key not in reference, "Duplicate retained business-result reference")
            reference[key] = row["expected"]["result"]
    require(set(reference) == {(mode, optimization)
            for mode in ("list", "one", "page")
            for optimization in ("plain", "id_set", "continuous")},
            "Require every retained query/pagination business result")
    return cases, reference


def validate_outputs(inputs, outputs, reference):
    expected_inputs, expected_reference = reference_inputs()
    require(canonical(inputs) == canonical(expected_inputs),
            "Require the complete unchanged resource-case sequence")
    require(type(reference) is dict, "Require the declared business-result reference map")
    require(canonical([[list(key), value] for key, value in sorted(reference.items())])
            == canonical([[list(key), value] for key, value in sorted(expected_reference.items())]),
            "Do not replace the retained complete business results")
    require(type(outputs) is list and len(outputs) == len(inputs),
            "Require exactly one observation for every resource case")
    comparisons = 0
    for case, actual in zip(inputs, outputs):
        require(type(actual) is dict and actual.get("pending") is True
                and actual.get("closed") is True,
                "Every request must suspend and release its Context")
        keys = {"pending", "closed"}
        fields = set()
        if case["action"] != "close":
            keys.add("retry")
            fields.add("retry")
            if case["action"] == "cancel":
                keys.add("cancelled")
                require(actual.get("cancelled") is True,
                        "Cancellation must release captured work")
            else:
                keys.add("expired_rejected")
                expired = case["profile"] in ("provider_dead", "store_dead")
                require(type(actual.get("expired_rejected")) is bool
                        and actual["expired_rejected"] is expired,
                        "Reject exactly the destroyed dependencies still used by this request")
                if case["profile"] == "policy":
                    keys.add("policy_denied")
                    require(actual.get("policy_denied") is True,
                            "The next facet must apply the current application Policy")
                elif not expired:
                    keys.add("result")
                    fields.add("result")
        require(set(actual) == keys, "Missing or unexpected resource observation fields")
        for field in fields:
            require(canonical(actual[field])
                    == canonical(reference[(case["mode"], case["optimization"])]),
                    "Complete unchanged-data business result differs: " + field)
            comparisons += 1
    require(comparisons == 174, "Require all 174 current business-result comparisons")
    return {"cases": len(inputs), "business_result_comparisons": comparisons}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--cpp", type=Path, required=True)
    parser.add_argument("--record", type=Path)
    args = parser.parse_args(argv)
    require(args.record is None or not args.record.exists(), "Preserve previous evidence")
    inputs, reference = reference_inputs()
    command = [str(args.cpp.resolve())]
    result = subprocess.run(command, input="".join(json.dumps(case) + "\n" for case in inputs),
                            text=True, capture_output=True, timeout=180,
                            env=dict(os.environ, TEAQL_LOG_ENDPOINT="off"))
    record = {"schema": "teaql.cpp.current_deferred_resources.v1", "complete": True,
              "command": command, "binary_exit_code": result.returncode,
              "inputs": inputs, "stdout": result.stdout, "stderr": result.stderr,
              "current_rust_generator_parity_claimed": False, "whole_goal_complete": False}
    try:
        require(result.returncode == 0, "Current resource observer failed: " + result.stderr)
        lines = result.stdout.split("\n")
        if lines and lines[-1] == "":
            lines.pop()
        outputs = [strict_json(line) for line in lines]
        record.update(validate_outputs(inputs, outputs, reference))
        record["outputs"] = outputs
        record["passed"] = True
    except (ValueError, KeyError, TypeError) as error:
        record.update(passed=False, error=str(error))
        raise
    finally:
        if args.record:
            payload = (json.dumps(record, indent=2, ensure_ascii=False,
                                  allow_nan=False) + "\n").encode()
            if args.record.suffix == ".gz":
                payload = gzip.compress(payload, mtime=0)
            with args.record.open("xb") as output:
                output.write(payload)
    print("Current resource requests: 143 cases and 174 complete business results passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
