#!/usr/bin/env python3
"""Reproduce the locked migration source index; this is not semantic acceptance."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
RUNTIME = "ebbc6c3ef3f241e4f35f4db997944fe31853cc51"
GENERATOR = "2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7"
HISTORICAL = "fe82a18982415f1746df9a2cf7c42f5e9abdc6d3"
CRATES = {"teaql-core", "teaql-data-service", "teaql-sql", "teaql-runtime",
          "teaql-provider-sqlite", "teaql-macros"}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def validate_targets(targets):
    require(isinstance(targets, dict), "Migration targets must be an object")
    require(targets.get("schema") == "teaql.cpp.migration_targets.v1",
            "Wrong migration target schema")
    for name, version, commit, repository in (
        ("runtime", "8.2.0", RUNTIME, "https://github.com/teaql/teaql-rs.git"),
        ("generator", "4.3.0", GENERATOR, "https://github.com/teaql/teaql-code-gen.git"),
    ):
        entry = targets.get(name)
        require(isinstance(entry, dict), "Missing reference: " + name)
        require(entry.get("version") == version and entry.get("tag") == "v" + version
                and entry.get("commit") == commit and entry.get("repository") == repository,
                "Wrong locked reference: " + name)
        reference = entry.get("reference")
        require(isinstance(reference, str) and bool(reference), "Missing reference path: " + name)
        parts = Path(reference).parts
        require(not Path(reference).is_absolute() and len(parts) == 2
                and parts[0] == ".reference" and parts[1] not in (".", ".."),
                "Reference must be a direct child of .reference: " + name)
    require(targets.get("historical_runtime_lock") == "docs/parity/baselines/v5_0_6.lock.json",
            "Historical reference must retain its dedicated lock")


def git(reference, *arguments):
    return subprocess.check_output(["git", "-C", str(reference), *arguments], text=True).strip()


def verify_reference(root, entry):
    reference = (root / entry["reference"]).resolve()
    require(reference.parent == (root / ".reference").resolve(),
            "Reference path resolves outside the reference directory")
    require(git(reference, "rev-parse", "HEAD") == entry["commit"],
            "Reference HEAD differs from the locked revision")
    require(not git(reference, "status", "--porcelain"), "Reference contains local edits")
    return reference


def make_inventory(root, targets):
    validate_targets(targets)
    runtime = verify_reference(root, targets["runtime"])
    verify_reference(root, targets["generator"])
    historical = json.loads((root / targets["historical_runtime_lock"]).read_text())
    require(historical.get("version") == "5.0.6" and historical.get("commit") == HISTORICAL,
            "Historical source identity changed")
    previous_paths = set(git(runtime, "ls-tree", "-r", "--name-only", HISTORICAL).splitlines())
    files = []
    for path in git(runtime, "ls-tree", "-r", "--name-only", RUNTIME).splitlines():
        parts = path.split("/")
        if (len(parts) < 3 or parts[0] not in CRATES or parts[1] not in ("src", "tests")
                or not path.endswith((".rs", ".json"))):
            continue
        data = subprocess.check_output(["git", "-C", str(runtime), "show", RUNTIME + ":" + path])
        prior = (subprocess.check_output(["git", "-C", str(runtime), "show",
                                          HISTORICAL + ":" + path])
                 if path in previous_paths else None)
        old_sha = hashlib.sha256(prior).hexdigest() if prior is not None else None
        digest = hashlib.sha256(data).hexdigest()
        files.append({
            "path": path, "sha256": digest, "previous_sha256": old_sha,
            "change": "unchanged" if digest == old_sha else "changed" if old_sha else "new",
            "scope_status": "pending_review",
            "declarations": [{"kind": match[1], "name": match[2]} for match in re.finditer(
                r"^pub(?:\(crate\))?\s+(struct|enum|trait|type)\s+(\w+)", data.decode(), re.M)],
            "cpp_owner": (parts[0].replace("-", "_") if parts[0] != "teaql-macros"
                          else "runtime contracts and independent C++ generator"),
            "evidence": [],
        })
    require(bool(files), "The locked source inventory is empty")
    return {
        "schema": "teaql.cpp.source_inventory.v8_2_0",
        "runtime_commit": RUNTIME, "generator_commit": GENERATOR,
        "note": ("Lexical inventory and review queue only. All responsibilities remain pending "
                 "until section-level review and actual qualification. Contains source tests and catalogs."),
        "crates": sorted(CRATES), "counts": dict(Counter(row["change"] for row in files)),
        "files": files,
    }


def validate_inventory(record, expected):
    require(isinstance(record, dict) and record == expected,
            "Inventory differs from exact original sources or its declared index scope")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--targets", type=Path, default=ROOT / "migration_targets.lock.json")
    parser.add_argument("--inventory", type=Path,
                        default=ROOT / "docs/parity/v8_2_0/source_inventory.json")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args(argv)
    try:
        expected = make_inventory(ROOT, json.loads(args.targets.read_text()))
        if args.check:
            validate_inventory(json.loads(args.inventory.read_text()), expected)
        else:
            args.inventory.parent.mkdir(parents=True, exist_ok=True)
            args.inventory.write_text(json.dumps(expected, indent=2) + "\n")
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        parser.exit(2, str(error) + "\n")
    print(f"Verified migration references and {len(expected['files'])} indexed sources; "
          "semantic acceptance remains separate")


if __name__ == "__main__":
    main()
