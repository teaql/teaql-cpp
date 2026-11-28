#!/usr/bin/env python3
"""Exercise stream decision acceptance under ordinary/optimized Python and import."""
import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import stream_capture_decision_contract as contract


def require_rejection(callback, label):
    try:
        callback()
    except (ValueError, TypeError, KeyError):
        return
    raise RuntimeError("Corrupt stream evidence was accepted: " + label)


def sample_receipt(cases):
    observations = {}
    for case in cases:
        item = case["input"]
        select = item["select"]
        bits = item["diagnostics"]
        delivered = int(item["consume"] in ["one", "end"])
        observations[case["name"]] = {
            "request_capture": select or bits[1], "request_debug": select or bits[2],
            "observer": select or bits[1], "sdk_reads": 0 if select else 3,
            "intent_classifications": int(select or bits[0]), "opens": 1, "closes": 1,
            "dynamic": item["dynamic"], "chunks": delivered, "rows": delivered,
            "pending": item["consume"] == "pending"}
    return {"schema": contract.SCHEMA, "runtime_commit": contract.COMMIT,
            "corpus_sha256": contract.digest(contract.CORPUS),
            "fixture_sha256": contract.digest(contract.FIXTURE),
            "source_sha256": contract.reference_hashes(), "observations": observations}


def main():
    specification = importlib.util.spec_from_file_location("imported_stream_contract", contract.__file__)
    imported = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(imported)
    valid = contract.strict_json(contract.CORPUS.read_text())
    cases = contract.validate_corpus(valid)
    receipt = sample_receipt(cases)
    bad_corpora = []
    for kind in range(12):
        value = copy.deepcopy(valid)
        if kind == 0: value["schema"] = "old"
        elif kind == 1: value["cases"].pop()
        elif kind == 2: value["cases"][-1] = copy.deepcopy(value["cases"][0])
        elif kind == 3: value["cases"][0]["input"]["select"] = 0
        elif kind == 4: value["cases"][0]["input"]["dynamic"] = 0
        elif kind == 5: value["cases"][0]["input"]["diagnostics"][0] = 0
        elif kind == 6: value["cases"][0]["input"]["diagnostics"].pop()
        elif kind == 7: value["cases"][0]["input"]["consume"] = "ignored"
        elif kind == 8: value["cases"][0]["name"] = "different"
        elif kind == 9: value["cases"][0]["extra"] = True
        elif kind == 10: value["cases"].reverse()
        else: value["extra"] = True
        bad_corpora.append(value)
    bad_receipts = []
    first_name = cases[0]["name"]
    for kind in range(14):
        value = copy.deepcopy(receipt)
        if kind == 0: value["schema"] = "old"
        elif kind == 1: value["runtime_commit"] = "0" * 40
        elif kind == 2: value["corpus_sha256"] = "0" * 64
        elif kind == 3: value["fixture_sha256"] = "0" * 64
        elif kind == 4: value["source_sha256"][contract.SOURCES[0]] = "0" * 64
        elif kind == 5: value["source_sha256"].pop(contract.SOURCES[0])
        elif kind == 6: value["observations"].pop(first_name)
        elif kind == 7: value["observations"]["unexpected"] = value["observations"][first_name]
        elif kind == 8: value["observations"][first_name]["rows"] = False
        elif kind == 9: value["observations"][first_name]["sdk_reads"] = True
        elif kind == 10: value["observations"][first_name]["request_capture"] = 0
        elif kind == 11: value["observations"][first_name]["closes"] = 0
        elif kind == 12: value["observations"][first_name]["sdk_reads"] = 17
        else: value["extra"] = True
        bad_receipts.append(value)
    sample = receipt["observations"][first_name]
    stdout = "TEAQL_PROBE_RESULT " + json.dumps(sample) + "\n"
    bad_protocols = [(False, stdout, ""), (1, stdout, ""), (0, "", ""),
                     (0, stdout + stdout, ""), (0, stdout, "unknown diagnostic"),
                     (0, stdout, "AddressSanitizer: failure"), (0, stdout, "runtime error: failure"),
                     (0, stdout, contract.NOTICE + contract.NOTICE), (0, None, ""),
                     (0, stdout, None), (0, 'TEAQL_PROBE_RESULT {"x":1,"x":2}\n', "")]
    for helper in [contract, imported]:
        helper.validate_corpus(valid)
        helper.validate_expected(receipt, cases)
        helper.validate_result(helper.parse_result(0, stdout, ""), cases[0])
        helper.validate_result(helper.parse_result(0, stdout, contract.NOTICE), cases[0])
        if helper.same({"count": 1}, {"count": True}):
            raise RuntimeError("Boolean and integer evidence compared equal")
        for index, value in enumerate(bad_corpora):
            require_rejection(lambda value=value: helper.validate_corpus(value), "corpus " + str(index))
        for index, value in enumerate(bad_receipts):
            require_rejection(lambda value=value: helper.validate_expected(value, cases), "receipt " + str(index))
        for index, value in enumerate(bad_protocols):
            require_rejection(lambda value=value: helper.parse_result(*value), "protocol " + str(index))
        require_rejection(lambda: helper.strict_json('{"x":NaN}'), "nonfinite JSON")
        require_rejection(lambda: helper.strict_json('{"x":1,"x":2}'), "duplicate JSON")
    with tempfile.TemporaryDirectory(prefix="teaql_stream_capture_controls_") as directory:
        owned = Path(directory)
        marker = owned / "executed"
        fake = owned / "candidate"
        fake.write_text("#!/usr/bin/env python3\nfrom pathlib import Path\nPath(" + repr(str(marker)) + ").touch()\n")
        fake.chmod(0o700)
        for value in bad_receipts[:6]:
            expected = owned / "expected.json"
            expected.write_text(json.dumps(value))
            argv = [sys.executable] + (["-" + "O" * sys.flags.optimize] if sys.flags.optimize else [])
            argv += [str(contract.HERE / "compare_stream_capture_decision.py"), "--cpp", str(fake),
                     "--expected", str(expected)]
            result = subprocess.run(argv, text=True, capture_output=True, timeout=15)
            if result.returncode == 0 or marker.exists():
                raise RuntimeError("Invalid receipt reached candidate execution")
    print("Stream capture controls: 12 corpora, 14 receipts, 11 protocols rejected directly and after import; six CLI preflight failures")


if __name__ == "__main__":
    main()
