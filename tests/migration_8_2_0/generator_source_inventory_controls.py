#!/usr/bin/env python3
"""Exercise the generator source index through CLI and imported validators."""

import copy
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts/generator_source_inventory_8_2_0.py"


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def worker():
    sys.path.insert(0, str(ROOT / "scripts"))
    spec = importlib.util.spec_from_file_location("generator_index", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    targets = json.loads((ROOT / "migration_targets.lock.json").read_text())
    expected = module.make_inventory(ROOT, targets)
    current = json.loads(module.DEFAULT_INVENTORY.read_text())
    module.validate_inventory(current, expected)
    capability_ids = {row["id"] for row in json.loads(
        (ROOT / "docs/parity/v8_2_0/generator_capability_ledger.json").read_text())["capabilities"]}
    require(all(set(row["capability_ids"]) <= capability_ids for row in current["files"]),
            "Source index refers to an absent capability owner")
    changes = []
    for key, value in (
        ("generator_commit", "0" * 40), ("runtime_commit", "0" * 40),
        ("semantic_acceptance_claimed", True), ("semantic_acceptance_claimed", 0),
        ("whole_stage_complete", True), ("whole_goal_complete", True),
        ("boundary", "Complete semantic acceptance"), ("schema", "unknown"),
    ):
        damaged = copy.deepcopy(current)
        damaged[key] = value
        changes.append(damaged)
    for key, value in (("sha256", "0" * 64), ("path", "../foreign"),
                       ("scope", "qualified"), ("capability_ids", [])):
        damaged = copy.deepcopy(current)
        damaged["files"][0][key] = value
        changes.append(damaged)
    for modify in (
        lambda data: data["files"].pop(),
        lambda data: data["files"].append(copy.deepcopy(data["files"][0])),
        lambda data: data["builtin_scalar_types"].pop(),
        lambda data: data["counts"].update(files=float(data["counts"]["files"])),
        lambda data: data["counts"].update(template_condition_occurrences=-1),
        lambda data: next(row for row in data["files"] if row["template_conditions"])
        ["template_conditions"][0].update(line=0),
    ):
        damaged = copy.deepcopy(current)
        modify(damaged)
        changes.append(damaged)
    changes.extend([None, [], {}])
    rejected = 0
    for damaged in changes:
        try:
            module.validate_inventory(damaged, expected)
        except ValueError:
            rejected += 1
        else:
            raise RuntimeError("Imported validator accepted a damaged inventory")
    optimize = ["-O"] if sys.flags.optimize else []
    command = [sys.executable, *optimize, str(SCRIPT)]
    subprocess.run([*command, "--check"], check=True, capture_output=True, text=True)
    with tempfile.TemporaryDirectory(prefix="teaql_generator_index_controls_") as temporary:
        bad = Path(temporary) / "inventory.json"
        bad.write_text(json.dumps(changes[0]))
        for arguments in (["--check", "--inventory", str(bad)],
                          ["--inventory", str(bad)]):
            result = subprocess.run([*command, *arguments], capture_output=True, text=True)
            require(result.returncode == 2, "CLI admitted corruption or overwrote existing evidence")
            require(json.loads(bad.read_text()) == changes[0], "CLI replaced retained input")
            rejected += 1
    print(json.dumps({"status": "passed", "optimized": bool(sys.flags.optimize),
                      "files": len(current["files"]), "rejected": rejected,
                      "cli_and_imported": True, "semantic_acceptance_claimed": False}))


def main():
    if sys.argv[1:] == ["--worker"]:
        worker()
        return
    require(len(sys.argv) == 1, "Unexpected control runner argument")
    environment = dict(os.environ)
    environment.pop("PYTHONOPTIMIZE", None)
    for optimize in ([], ["-O"]):
        subprocess.run([sys.executable, *optimize, str(Path(__file__).resolve()), "--worker"],
                       check=True, env=environment)


if __name__ == "__main__":
    main()
