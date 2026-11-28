#!/usr/bin/env python3
"""Reject corrupt transaction evidence under ordinary/optimized Python and import."""
import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import transaction_stream_observation_contract as contract


def require_rejection(callback, label):
    try:
        callback()
    except (ValueError, TypeError, KeyError):
        return
    raise RuntimeError("Corrupt transaction evidence was accepted: " + label)


def sample_receipt(cases):
    observation = {"provider_calls": 0, "native_polls": 0, "native_closed": False,
        "native_active": [], "scope_starts": 0, "scope_finishes": [], "scope_drops": 0,
        "observations": [{"count": 0, "outcome": "cancelled", "correlated": False}],
        "release_before_finish": True, "release_before_sink": True, "active_after": False,
        "chunks": [], "values": [], "errors": 0, "original_error": True,
        "compile_error": False, "pending": False}
    return {"schema": contract.SCHEMA, "runtime_commit": contract.COMMIT,
            "corpus_sha256": contract.digest(contract.CORPUS),
            "fixture_sha256": contract.digest(contract.FIXTURE),
            "source_sha256": contract.reference_hashes(),
            "observations": {case["name"]: copy.deepcopy(observation) for case in cases}}


def main():
    specification = importlib.util.spec_from_file_location("imported_transaction_contract", contract.__file__)
    imported = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(imported)
    valid = contract.strict_json(contract.CORPUS.read_text())
    cases = contract.validate_corpus(valid)
    receipt = sample_receipt(cases)
    bad_corpora = []
    for kind in range(16):
        value = copy.deepcopy(valid)
        item = value["cases"][0]["input"]
        if kind == 0: value["schema"] = "old"
        elif kind == 1: value["cases"].pop()
        elif kind == 2: value["cases"][-1] = copy.deepcopy(value["cases"][0])
        elif kind == 3: item["capture"] = 0
        elif kind == 4: item["observed"] = 0
        elif kind == 5: item["factory"] = 0
        elif kind == 6: item["rows"] = False
        elif kind == 7: item["chunk"] = False
        elif kind == 8: item["consume"] = "ignored"
        elif kind == 9: item["outcome"] = "ignored"
        elif kind == 10: item["fault"] = "ignored"
        elif kind == 11: item["known"] = 1
        elif kind == 12: value["cases"][0]["name"] = "different"
        elif kind == 13: value["cases"][0]["extra"] = True
        elif kind == 14: value["cases"].reverse()
        else: value["extra"] = True
        bad_corpora.append(value)
    bad_receipts = []
    first_name = cases[0]["name"]
    for kind in range(24):
        value = copy.deepcopy(receipt)
        item = value["observations"][first_name]
        if kind == 0: value["schema"] = "old"
        elif kind == 1: value["runtime_commit"] = "0" * 40
        elif kind == 2: value["corpus_sha256"] = "0" * 64
        elif kind == 3: value["fixture_sha256"] = "0" * 64
        elif kind == 4: value["source_sha256"][contract.SOURCES[0]] = "0" * 64
        elif kind == 5: value["source_sha256"].pop(contract.SOURCES[0])
        elif kind == 6: value["observations"].pop(first_name)
        elif kind == 7: value["observations"]["unexpected"] = item
        elif kind == 8: item["native_closed"] = 0
        elif kind == 9: item["provider_calls"] = True
        elif kind == 10: item["native_polls"] = 17
        elif kind == 11: item["native_active"] = [1]
        elif kind == 12: item["scope_finishes"] = ["unknown"]
        elif kind == 13: item["chunks"] = [True]
        elif kind == 14: item["values"] = [True]
        elif kind == 15: item["observations"][0]["count"] = True
        elif kind == 16: item["observations"][0]["outcome"] = False
        elif kind == 17: item["observations"][0]["correlated"] = 0
        elif kind == 18: item["observations"][0]["extra"] = 0
        elif kind == 19: item["observations"][0]["count"] = 6
        elif kind == 20: item["chunks"] = [2]
        elif kind == 21: item.pop("errors")
        elif kind == 22: item["scope_starts"] = -1
        else: value["extra"] = True
        bad_receipts.append(value)
    sample = receipt["observations"][first_name]
    stdout = "TEAQL_PROBE_RESULT " + json.dumps(sample) + "\n"
    bad_protocols = [(False, stdout, ""), (1, stdout, ""), (0, "", ""),
                     (0, stdout + stdout, ""), (0, stdout, "unknown diagnostic"),
                     (0, stdout, "AddressSanitizer: failure"), (0, stdout, "runtime error: failure"),
                     (0, None, ""), (0, stdout, None),
                     (0, 'TEAQL_PROBE_RESULT {"x":1,"x":2}\n', ""),
                     (0, 'TEAQL_PROBE_RESULT {"x":NaN}\n', "")]
    for helper in [contract, imported]:
        helper.validate_corpus(valid)
        helper.validate_expected(receipt, cases)
        helper.validate_result(helper.parse_result(0, stdout, ""), cases[0])
        if helper.same({"count": 1}, {"count": True}):
            raise RuntimeError("Boolean and integer evidence compared equal")
        for index, value in enumerate(bad_corpora):
            require_rejection(lambda value=value: helper.validate_corpus(value), "corpus " + str(index))
        for index, value in enumerate(bad_receipts):
            require_rejection(lambda value=value: helper.validate_expected(value, cases), "receipt " + str(index))
        for index, value in enumerate(bad_protocols):
            require_rejection(lambda value=value: helper.parse_result(*value), "protocol " + str(index))
        for incomplete in [[], cases[:-1], list(reversed(cases))]:
            require_rejection(lambda value=incomplete: helper.validate_expected(receipt, value),
                              "imported receipt helper incomplete input")
        require_rejection(lambda: helper.strict_json('{"x":NaN}'), "nonfinite JSON")
        require_rejection(lambda: helper.strict_json('{"x":1,"x":2}'), "duplicate JSON")
    with tempfile.TemporaryDirectory(prefix="teaql_transaction_stream_controls_") as directory:
        owned = Path(directory)
        marker = owned / "executed"
        fake = owned / "candidate"
        fake.write_text("#!/usr/bin/env python3\nfrom pathlib import Path\nPath(" + repr(str(marker)) + ").touch()\n")
        fake.chmod(0o700)
        for value in bad_receipts[:6]:
            expected = owned / "expected.json"
            expected.write_text(json.dumps(value))
            argv = [sys.executable] + (["-" + "O" * sys.flags.optimize] if sys.flags.optimize else [])
            argv += [str(contract.HERE / "compare_transaction_stream_observation.py"), "--cpp", str(fake),
                     "--expected", str(expected)]
            result = subprocess.run(argv, text=True, capture_output=True, timeout=15)
            if result.returncode == 0 or marker.exists():
                raise RuntimeError("Invalid receipt reached candidate execution")
    print("Transaction stream controls: 16 corpora, 24 receipts, 11 protocols rejected directly and after import; six CLI preflight failures")


if __name__ == "__main__":
    main()
