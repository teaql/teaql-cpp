#!/usr/bin/env python3
"""Check migration index admission in ordinary and optimized Python."""
import copy
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts/migration_source_inventory_8_2_0.py"


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def worker():
    specification = importlib.util.spec_from_file_location("migration_index", SCRIPT)
    module = importlib.util.module_from_spec(specification)
    specification.loader.exec_module(module)
    targets = json.loads((ROOT / "migration_targets.lock.json").read_text())
    expected = module.make_inventory(ROOT, targets)
    current = json.loads((ROOT / "docs/parity/v8_2_0/source_inventory.json").read_text())
    module.validate_inventory(current, expected)
    rejected = 0

    def rejects(callback, message):
        nonlocal rejected
        try:
            callback()
        except ValueError:
            rejected += 1
        else:
            raise RuntimeError("Accepted corruption: " + message)

    for key, value in (("commit", "0" * 40), ("version", "5.0.6"),
                       ("repository", "https://example.invalid/source"),
                       ("reference", "../foreign"), ("reference", "/tmp/foreign")):
        damaged = copy.deepcopy(targets)
        damaged["runtime"][key] = value
        rejects(lambda: module.validate_targets(damaged), "runtime " + key)
    for damaged in (None, {}, dict(targets, generator=None),
                    dict(targets, historical_runtime_lock="upstream.lock.json")):
        rejects(lambda: module.validate_targets(damaged), "target shape/history")

    changes = []
    damaged = copy.deepcopy(current)
    damaged["files"][0]["sha256"] = "0" * 64
    changes.append(damaged)
    damaged = copy.deepcopy(current)
    damaged["files"].pop()
    changes.append(damaged)
    damaged = copy.deepcopy(current)
    damaged["files"].append(copy.deepcopy(damaged["files"][0]))
    changes.append(damaged)
    damaged = copy.deepcopy(current)
    damaged["files"][0]["scope_status"] = "accepted"
    changes.append(damaged)
    damaged = copy.deepcopy(current)
    damaged["counts"]["new"] += 1
    changes.append(damaged)
    damaged = copy.deepcopy(current)
    damaged["whole_goal_complete"] = True
    changes.append(damaged)
    for damaged in changes:
        rejects(lambda: module.validate_inventory(damaged, expected), "inventory contents/scope")

    optimize = ["-O"] if sys.flags.optimize else []
    good = subprocess.run([sys.executable, *optimize, str(SCRIPT), "--check"],
                          capture_output=True, text=True)
    require(good.returncode == 0, good.stdout + good.stderr)
    with tempfile.TemporaryDirectory(prefix="teaql_migration_index_controls_") as temporary:
        directory = Path(temporary)
        bad_targets = directory / "targets.json"
        bad_targets.write_text(json.dumps(dict(targets, runtime=None)))
        bad_inventory = directory / "inventory.json"
        bad_inventory.write_text(json.dumps(changes[0]))
        for arguments in (["--targets", str(bad_targets)],
                          ["--inventory", str(bad_inventory)]):
            failed = subprocess.run([sys.executable, *optimize, str(SCRIPT), "--check", *arguments],
                                    capture_output=True, text=True)
            require(failed.returncode == 2, "CLI accepted invalid input: " + repr(arguments))
            rejected += 1
    print(f"Migration index: CLI/imported checks passed; {rejected} corruptions rejected; "
          f"optimized={bool(sys.flags.optimize)}")


def main():
    if len(sys.argv) == 2 and sys.argv[1] == "--worker":
        worker()
        return
    require(len(sys.argv) == 1, "Unexpected control-runner argument")
    environment = dict(os.environ)
    environment.pop("PYTHONOPTIMIZE", None)
    for optimize in ([], ["-O"]):
        subprocess.run([sys.executable, *optimize, str(Path(__file__).resolve()), "--worker"],
                       env=environment, check=True)


if __name__ == "__main__":
    main()
