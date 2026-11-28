"""Exercise current deferred-resource validation with complete and corrupted observations."""

import argparse
import copy
import gzip
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[2]
PROGRAM = Path(__file__).with_name("deferred_resource_current.py")
OBSERVATIONS = ROOT / "measurements/migration/2026_11_23_rust_8_2_0/m7_deferred_resource_current_observations.json.gz"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--observations", type=Path, default=OBSERVATIONS)
    parser.add_argument("--record", type=Path)
    args = parser.parse_args(argv)
    require(args.record is None or not args.record.exists(), "Preserve previous controls")
    spec = importlib.util.spec_from_file_location("current_resource_contract", PROGRAM)
    contract = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(contract)
    saved = contract.strict_json(gzip.decompress(args.observations.read_bytes()))
    require(saved.get("passed") is True and saved.get("binary_exit_code") == 0,
            "Controls need complete actual successful observer execution")
    inputs, reference = contract.reference_inputs()
    require(contract.canonical(inputs) == contract.canonical(saved["inputs"]),
            "Controls must retain every actual input")
    outputs = saved["outputs"]
    expected = {"cases": 143, "business_result_comparisons": 174}
    require(contract.validate_outputs(inputs, outputs, reference) == expected,
            "Rejecting the actual complete observation")
    reordered = [dict(reversed(list(row.items()))) for row in outputs]
    require(contract.validate_outputs(inputs, reordered, dict(reversed(list(reference.items()))))
            == expected, "JSON object insertion order must not change business values")

    refused = []

    def reject(name, action):
        try:
            action()
        except (ValueError, KeyError, TypeError):
            refused.append(name)
        else:
            raise ValueError("Accepted corrupt current resource evidence: " + name)

    def changed_output(name, index, mutate):
        changed = copy.deepcopy(outputs)
        mutate(changed[index])
        reject(name, lambda: contract.validate_outputs(inputs, changed, reference))

    for name, changed in [("no_inputs", []), ("missing_input", inputs[:-1]),
                          ("extra_input", inputs + [inputs[0]])]:
        reject(name, lambda changed=changed: contract.validate_outputs(changed, outputs, reference))
    changed = copy.deepcopy(inputs)
    changed[0]["include_all"] = 1
    reject("numeric_input_boolean", lambda: contract.validate_outputs(changed, outputs, reference))
    for name, changed in [("no_outputs", []), ("missing_output", outputs[:-1]),
                          ("extra_output", outputs + [outputs[0]])]:
        reject(name, lambda changed=changed: contract.validate_outputs(inputs, changed, reference))
    for field in ("pending", "closed"):
        for label, value in [("false", False), ("integer", 1), ("float", 1.0)]:
            changed_output(field + "_" + label, 0,
                           lambda row, field=field, value=value: row.update({field: value}))
    changed_output("unknown_observation", 0, lambda row: row.update(unreviewed=True))
    changed_output("missing_result", 0, lambda row: row.pop("result"))
    changed_output("wrong_complete_result", 0,
                   lambda row: row.update(result={"corrupted": True}))
    changed_output("missing_retry", 0, lambda row: row.pop("retry"))

    def locate(profile=None, action="resume"):
        return next(index for index, case in enumerate(inputs)
                    if case["action"] == action
                    and (profile is None or case["profile"] == profile))

    for profile in ("provider_dead", "store_dead", "registry_dead"):
        index = locate(profile)
        changed_output(profile + "_wrong_expiration", index,
                       lambda row: row.update(expired_rejected=not row["expired_rejected"]))
        changed_output(profile + "_numeric_expiration", index,
                       lambda row: row.update(expired_rejected=int(row["expired_rejected"])))
    changed_output("completed_registry_lookup_must_keep_result", locate("registry_dead"),
                   lambda row: row.pop("result"))
    for label, value in [("false", False), ("integer", 1)]:
        changed_output("cancelled_" + label, locate(action="cancel"),
                       lambda row, value=value: row.update(cancelled=value))
        changed_output("policy_denied_" + label, locate("policy"),
                       lambda row, value=value: row.update(policy_denied=value))
    changed_output("close_must_not_publish_result", locate(action="close"),
                   lambda row: row.update(result={}))
    wrong_reference = copy.deepcopy(reference)
    wrong_reference[next(iter(wrong_reference))] = {"corrupted": True}
    reject("substituted_business_reference",
           lambda: contract.validate_outputs(inputs, outputs, wrong_reference))
    reject("invalid_business_reference_type",
           lambda: contract.validate_outputs(inputs, outputs, []))
    reject("duplicate_json_key", lambda: contract.strict_json('{"pending":true,"pending":false}'))
    reject("nonfinite_json_number", lambda: contract.strict_json('NaN'))

    cli_results = []
    with tempfile.TemporaryDirectory(prefix="teaql_current_resource_controls_") as name:
        owned = Path(name)
        replay = owned / "replay"
        payload = owned / "payload.json"
        replay.write_text(
            "#!" + sys.executable + "\n"
            "import json, pathlib, sys\n"
            "data=json.loads(pathlib.Path(__file__).with_name('payload.json').read_text())\n"
            "actual=[json.loads(line) for line in sys.stdin]\n"
            "if json.dumps(actual, sort_keys=True)!=json.dumps(data['inputs'], sort_keys=True):\n"
            "    raise SystemExit(23)\n"
            "sys.stdout.write(data['stdout'])\n"
            "sys.stderr.write(data['stderr'])\n"
            "raise SystemExit(data['exit_code'])\n")
        replay.chmod(0o700)
        flags = ["-B"] + (["-O"] if sys.flags.optimize else [])
        for label, stdout, stderr, binary_code, success in [
                ("complete", saved["stdout"], saved["stderr"], 0, True),
                ("blank_record", "\n" + saved["stdout"], "", 0, False),
                ("failed_observer", saved["stdout"], "observer failure witness\n", 19, False)]:
            payload.write_text(json.dumps({"inputs": inputs, "stdout": stdout,
                                           "stderr": stderr, "exit_code": binary_code}))
            evidence = owned / (label + ".json.gz")
            command = [sys.executable, *flags, str(PROGRAM), "--cpp", str(replay),
                       "--record", str(evidence)]
            result = subprocess.run(command, cwd=owned, capture_output=True, text=True,
                                    timeout=30)
            require((result.returncode == 0) is success,
                    "Unexpected actual CLI decision: " + label + " " + result.stderr)
            retained = contract.strict_json(gzip.decompress(evidence.read_bytes()))
            require(retained["passed"] is success
                    and retained["binary_exit_code"] == binary_code
                    and retained["stdout"] == stdout and retained["stderr"] == stderr,
                    "CLI discarded or changed raw observer diagnostics")
            cli_results.append({"name": label, "command": command,
                                "exit_code": result.returncode, "accepted": success})
        retained_path = owned / "complete.json.gz"
        retained_bytes = retained_path.read_bytes()
        command = [sys.executable, *flags, str(PROGRAM), "--cpp", str(replay),
                   "--record", str(retained_path)]
        result = subprocess.run(command, cwd=owned, capture_output=True, text=True, timeout=30)
        require(result.returncode != 0 and retained_path.read_bytes() == retained_bytes,
                "An existing execution record was overwritten")
        cli_results.append({"name": "preserve_record", "command": command,
                            "exit_code": result.returncode, "accepted": False})
        record_bytes = sum(path.stat().st_size for path in owned.rglob("*") if path.is_file())
    require(not owned.exists(), "Owned control outputs were not removed")
    record = {"complete": True, "positive_validation_decisions": 2,
              "rejected_corruptions": refused, "actual_cli_decisions": cli_results,
              "optimized": bool(sys.flags.optimize), "native_runtime_execution": False,
              "owned_output_bytes_removed": record_bytes, "owned_directory_removed": True,
              "whole_goal_complete": False}
    if args.record:
        with args.record.open("x") as output:
            json.dump(record, output, indent=2)
            output.write("\n")
    print("Current resource controls:", len(refused), "corruptions rejected and 4 CLI decisions passed")
    return record


if __name__ == "__main__":
    main()
