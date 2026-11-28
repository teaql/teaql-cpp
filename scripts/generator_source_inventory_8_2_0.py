#!/usr/bin/env python3
"""Index locked Rust generator entry points, not semantic acceptance."""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import subprocess

from migration_source_inventory_8_2_0 import (
    GENERATOR, ROOT, RUNTIME, git, require, validate_targets, verify_reference,
)

RESOURCE_ROOT = "generator/src/main/resources/generator/"
MODEL_ROOT = "model/src/main/java/com/skynet/codegenerator/"
SHARED_MODEL = {
    MODEL_ROOT + "meta/" + name + ".java"
    for name in (
        "Attributes", "Type", "DataService", "FieldDescriptor", "ObjectDescriptor",
        "EntityObjectDescriptor", "Domain", "EntityDomain", "Candidate", "ReverseRelation",
    )
} | {
    MODEL_ROOT + "naming/" + name + ".java"
    for name in ("DataServiceNaming", "DomainNaming", "ObjectDescriptorNaming", "FieldDescriptorNaming")
}
DEFAULT_INVENTORY = ROOT / "docs/parity/v8_2_0/generator_source_inventory.json"


def selected(path):
    if path in SHARED_MODEL:
        return True
    if "/src/main/java/" in path and path.endswith(".java"):
        return Path(path).name.startswith("Rust") or "/codegenerator/rust/" in path
    if path.startswith(RESOURCE_ROOT):
        relative = path[len(RESOURCE_ROOT):]
        return relative.split("/", 1)[0].startswith("rust-") or relative == "standard-telemetry/rust.md"
    return False


def classify(path):
    if path.endswith(".stg.patch"):
        return "retained_patch_not_template", ["compiler_and_reference_binding"]
    if "/inference/" in path or "/rust-lib-inference/" in path:
        return "separate_inference_target_review_required", ["complete_generated_acceptance"]
    if "/rust-web-" in path:
        return "excluded_web_implementation", ["editable_console", "runtime_assembly"]
    if "/rust-assist-" in path or path.endswith("standard-telemetry/rust.md"):
        return "assist_section_review", ["markers_and_progressive_assist"]
    if "/rust-app-console/" in path or Path(path).name.startswith("RustWorkspace"):
        return "editable_workspace_and_shared_delivery", ["editable_console", "library_packaging"]
    if "/rust-lib-core/" in path:
        component = path[len(RESOURCE_ROOT + "rust-lib-core/"):].split("/", 1)[0]
        owners = {
            "behavior": ["checker_fix_governance_and_graph"],
            "cargo": ["compiler_and_reference_binding", "library_packaging"],
            "checker": ["checker_fix_governance_and_graph"],
            "entity": ["fixed_fields_symbols_and_metadata", "creation_and_joined_persistence", "model_json"],
            "expression": ["expression_diagnostics"],
            "lib": ["fixed_fields_symbols_and_metadata", "library_packaging"],
            "request": ["ordinary_requests_and_matching", "statistical_query_adapters", "live_rollup_publication"],
            "runtime": ["runtime_assembly"],
            "sample_data": ["constants_candidates_and_sample_data"],
        }
        require(component in owners, "Unclassified core template: " + path)
        return "core_template_section_review", owners[component]
    if path in SHARED_MODEL:
        return "shared_model_helper_section_review", ["fixed_fields_symbols_and_metadata", "complete_generated_acceptance"]
    return "rust_generator_or_naming_entry_point", ["complete_generated_acceptance"]


def occurrences(pattern, text):
    return [
        {"value": match[1], "line": text.count("\n", 0, match.start()) + 1}
        for match in re.finditer(pattern, text, re.MULTILINE)
    ]


def make_inventory(root, targets):
    validate_targets(targets)
    reference = verify_reference(root, targets["generator"])
    verify_reference(root, targets["runtime"])
    paths = git(reference, "ls-tree", "-r", "--name-only", GENERATOR).splitlines()
    rows = []
    scalar_types = []
    for path in filter(selected, paths):
        # Read immutable Git bytes so checkout newline filters cannot change the index.
        data = subprocess.check_output(["git", "-C", str(reference), "show", GENERATOR + ":" + path])
        text = data.decode("utf-8")
        scope, owners = classify(path)
        row = {
            "path": path, "sha256": hashlib.sha256(data).hexdigest(), "bytes": len(data),
            "scope": scope, "capability_ids": owners,
            "template_conditions": occurrences(r"<(?:if|elseif)\(([^\n<>]*)\)>", text)
            if path.endswith(".stg") else [],
            "literal_attribute_reads": occurrences(
                r'\bget(?:AttributeValue|BooleanAttribute|IntAttribute|LongAttribute)\(\s*"([^"\n]+)"', text)
            if path.endswith(".java") else [],
        }
        rows.append(row)
        if path.endswith("/RustTypeNaming.java"):
            scalar_types = [{"model_type": model, "rust_type": native}
                            for model, native in re.findall(r'Map\.entry\("([^"]+)",\s*"([^"]+)"\)', text)]
    require(rows and scalar_types, "Locked generator entry points or scalar declarations are missing")
    return {
        "schema": "teaql.cpp.generator_source_inventory.8_2_0.v1",
        "generator_commit": GENERATOR, "runtime_commit": RUNTIME,
        "semantic_acceptance_claimed": False, "whole_stage_complete": False,
        "whole_goal_complete": False,
        "boundary": (
            "Every tracked main Java Rust-named class, every class in the Rust generator package, "
            "all rust-* generator resources, the Rust telemetry guide and fourteen named shared "
            "model helpers. Conditions and literal getter calls are lexical source locations, "
            "not a Java/ST parser, transitive dependency closure or executed branch coverage."
        ),
        "counts": {
            "files": len(rows), "bytes": sum(row["bytes"] for row in rows),
            "by_scope": dict(sorted(Counter(row["scope"] for row in rows).items())),
            "template_condition_occurrences": sum(len(row["template_conditions"]) for row in rows),
            "literal_attribute_read_occurrences": sum(len(row["literal_attribute_reads"]) for row in rows),
            "builtin_scalar_types": len(scalar_types),
        },
        "builtin_scalar_types": scalar_types,
        "files": rows,
    }


def validate_inventory(record, expected):
    # Canonical JSON comparison also rejects bool/int and float/int substitutions.
    require(isinstance(record, dict), "Generator inventory must be an object")
    try:
        actual = json.dumps(record, sort_keys=True, allow_nan=False)
        wanted = json.dumps(expected, sort_keys=True, allow_nan=False)
    except (TypeError, ValueError) as error:
        raise ValueError("Invalid generator inventory JSON values") from error
    require(actual == wanted, "Generator inventory differs from the locked sources or declared scope")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--targets", type=Path, default=ROOT / "migration_targets.lock.json")
    parser.add_argument("--inventory", type=Path, default=DEFAULT_INVENTORY)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args(argv)
    try:
        expected = make_inventory(ROOT, json.loads(args.targets.read_text()))
        if args.check:
            validate_inventory(json.loads(args.inventory.read_text()), expected)
        else:
            require(not args.inventory.exists(), "Refusing to overwrite an existing inventory")
            args.inventory.parent.mkdir(parents=True, exist_ok=True)
            args.inventory.write_text(json.dumps(expected, indent=2) + "\n")
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        parser.exit(2, str(error) + "\n")
    print(json.dumps({"status": "source_inventory_verified", **expected["counts"],
                      "semantic_acceptance_claimed": False}, sort_keys=True))


if __name__ == "__main__":
    main()
