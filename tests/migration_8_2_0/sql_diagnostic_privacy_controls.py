#!/usr/bin/env python3
"""Reject malformed SQL privacy evidence directly, after import and before execution."""
import copy
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import sql_diagnostic_privacy_contract as contract


def reject(callback, label):
    try:
        callback()
    except (ValueError, TypeError, KeyError):
        return
    raise RuntimeError("Corrupt SQL privacy evidence was accepted: " + label)


def sample_receipt(cases):
    trace = [{"kind": "request", "name": "Probe", "detail": "safe"}]
    tree = [{"id": 0, "parentId": None, "kind": "comment", "name": "Probe", "detail": "safe", "method": "read"}]
    entry = {"sql": "SELECT ?", "debug": "safe", "pretty": "safe", "summary": "3 rows returned",
        "params": ["safe"], "comment": "safe", "purpose": "safe", "audit_reason": None,
        "trace": trace, "path": trace, "tree": tree, "lineage": trace, "mode": "safe",
        "omission": None, "masks": [True], "result_count": 3, "affected_rows": None, "elapsed_us": 0}
    attributes = {key: "safe" for key in ["teaql.sql.debug", "teaql.sql.log_mode", "teaql.sql.operation",
        "teaql.sql.outcome", "teaql.intent.comment", "teaql.intent.purpose"]}
    attributes.update({key: json.dumps(trace) for key in ["teaql.trace_chain", "teaql.trace_path", "teaql.mutation_lineage"]})
    attributes.update({"teaql.request_tree": json.dumps(tree), "teaql.sql.elapsed_us": 0, "teaql.sql.result_count": 3})
    observation = {"ok": True, "source_unchanged": True, "sensitive_warning": False,
        "logs": [entry], "unified": [entry],
        "diagnostics": [{"trace_id": "trace", "span_id": "span", "attributes": attributes}]}
    return {"schema": contract.SCHEMA, "runtime_commit": contract.COMMIT,
        "corpus_sha256": contract.digest(contract.CORPUS), "fixture_sha256": contract.digest(contract.FIXTURE),
        "source_sha256": contract.reference_hashes(),
        "observations": {case["name"]: copy.deepcopy(observation) for case in cases}}


def main():
    specification = importlib.util.spec_from_file_location("imported_sql_privacy_contract", contract.__file__)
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
        elif kind == 3: value["cases"][0]["input"]["scenario"] = "ignored"
        elif kind == 4: value["cases"][0]["input"]["logging"] = 0
        elif kind == 5: value["cases"][0]["input"]["diagnostics"] = 0
        elif kind == 6: value["cases"][0]["input"]["correlation"] = 0
        elif kind == 7: value["cases"][0]["name"] = "different"
        elif kind == 8: value["cases"][0]["extra"] = True
        elif kind == 9: value["cases"][0].pop("input")
        elif kind == 10: value["cases"].reverse()
        else: value["extra"] = True
        bad_corpora.append(value)
    bad_receipts = []
    first = cases[0]["name"]
    for kind in range(32):
        value = copy.deepcopy(receipt)
        item = value["observations"][first]
        entry = item["logs"][0]
        event = item["diagnostics"][0]
        if kind == 0: value["schema"] = "old"
        elif kind == 1: value["runtime_commit"] = "0" * 40
        elif kind == 2: value["corpus_sha256"] = "0" * 64
        elif kind == 3: value["fixture_sha256"] = "0" * 64
        elif kind == 4: value["source_sha256"][contract.SOURCES[0]] = "0" * 64
        elif kind == 5: value["source_sha256"].pop(contract.SOURCES[0])
        elif kind == 6: value["observations"].pop(first)
        elif kind == 7: value["observations"]["unexpected"] = item
        elif kind == 8: item["ok"] = 1
        elif kind == 9: item["source_unchanged"] = 1
        elif kind == 10: item["sensitive_warning"] = 0
        elif kind == 11: item["logs"] = None
        elif kind == 12: item["extra"] = True
        elif kind == 13: entry["result_count"] = True
        elif kind == 14: entry["elapsed_us"] = False
        elif kind == 15: entry["params"] = [float("nan")]
        elif kind == 16: entry["params"] = [{False: "value"}]
        elif kind == 17: entry["masks"] = [1]
        elif kind == 18: entry["tree"][0]["id"] = False
        elif kind == 19: entry["tree"][0]["parentId"] = False
        elif kind == 20: entry["tree"][0]["method"] = False
        elif kind == 21: event["trace_id"] = False
        elif kind == 22: event["attributes"]["unknown"] = "safe"
        elif kind == 23: event["attributes"].pop("teaql.sql.debug")
        elif kind == 24: event["attributes"]["teaql.sql.elapsed_us"] = 0.5
        elif kind == 25: event["attributes"]["teaql.sql.result_count"] = True
        elif kind == 26: event["attributes"]["teaql.request_tree"] = "invalid JSON"
        elif kind == 27: event["attributes"]["teaql.trace_path"] = "[false]"
        elif kind == 28: item["logs"] *= 3
        elif kind == 29: entry["affected_rows"] = 2**64
        elif kind == 30: entry["elapsed_us"] = 2**63
        else: value["extra"] = True
        bad_receipts.append(value)
    sample = copy.deepcopy(receipt["observations"][first])
    sample.pop("sensitive_warning")
    stdout = "TEAQL_PROBE_RESULT " + json.dumps(sample) + "\n"
    bad_protocols = [(False, stdout, ""), (1, stdout, ""), (0, "", ""), (0, stdout+stdout, ""),
        (0, stdout, "unexpected diagnostic"), (0, stdout, "AddressSanitizer: failure"),
        (0, stdout, "runtime error: failure"), (0, stdout, contract.NOTICE*2),
        (0, stdout, contract.WARNING*2), (0, None, ""), (0, stdout, None),
        (0, 'TEAQL_PROBE_RESULT {"x":1,"x":2}\n', ""),
        (0, 'TEAQL_PROBE_RESULT {"x":NaN}\n', ""),
        (0, 'TEAQL_PROBE_RESULT {"sensitive_warning":false}\n', "")]
    for helper in [contract, imported]:
        helper.validate_corpus(valid)
        helper.validate_expected(receipt, cases)
        for stderr in ["", contract.NOTICE, contract.WARNING, contract.NOTICE+contract.WARNING, contract.WARNING+contract.NOTICE]:
            result = helper.parse_result(0, stdout, stderr)
            helper.validate_result(result, cases[0])
            if result["sensitive_warning"] != (contract.WARNING in stderr):
                raise RuntimeError("Sensitive warning observation was lost")
        if helper.same({"count": 1}, {"count": True}):
            raise RuntimeError("Boolean and integer evidence compared equal")
        for index, value in enumerate(bad_corpora):
            reject(lambda value=value: helper.validate_corpus(value), "corpus " + str(index))
        for index, value in enumerate(bad_receipts):
            reject(lambda value=value: helper.validate_expected(value, cases), "receipt " + str(index))
        for index, value in enumerate(bad_protocols):
            reject(lambda value=value: helper.parse_result(*value), "protocol " + str(index))
        for incomplete in [[], cases[:-1], list(reversed(cases))]:
            reject(lambda value=incomplete: helper.validate_expected(receipt, value), "incomplete imported cases")
        reject(lambda: helper.strict_json('{"x":NaN}'), "nonfinite JSON")
        reject(lambda: helper.strict_json('{"x":1,"x":2}'), "duplicate JSON")
        reject(lambda: helper.validate_json_value(float("inf")), "imported nonfinite parameter")
        reject(lambda: helper.validate_json_value(object()), "imported non-JSON parameter")
        deep = None
        for _ in range(18): deep = [deep]
        reject(lambda: helper.validate_json_value(deep), "excessive nesting")
    with tempfile.TemporaryDirectory(prefix="teaql_sql_privacy_controls_") as directory:
        owned = Path(directory)
        marker = owned / "executed"
        fake = owned / "candidate"
        fake.write_text("#!/usr/bin/env python3\nfrom pathlib import Path\nPath(" + repr(str(marker)) + ").touch()\n")
        fake.chmod(0o700)
        for value in bad_receipts[:6]:
            expected = owned / "expected.json"
            expected.write_text(json.dumps(value))
            argv = [sys.executable] + (["-" + "O" * sys.flags.optimize] if sys.flags.optimize else [])
            argv += [str(contract.HERE / "compare_sql_diagnostic_privacy.py"), "--cpp", str(fake), "--expected", str(expected)]
            result = subprocess.run(argv, text=True, capture_output=True, timeout=15)
            if result.returncode == 0 or marker.exists():
                raise RuntimeError("Invalid receipt reached candidate execution")
    print("SQL privacy controls: 12 corpora, 32 receipts, 14 protocols rejected directly and after import; six CLI preflight failures")


if __name__ == "__main__":
    main()
