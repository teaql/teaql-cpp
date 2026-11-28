"""Replay the complete immutable 5.0.6 mutation-values observer family."""
import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

import historical_logging as helper
from stream_capture_decision_contract import same, strict_json

ROOT = helper.ROOT
CPP = helper.CPP
RUST = helper.RUST
GENERATOR = helper.GENERATOR
LOCK = ROOT / "docs/parity/baselines/mutation_values_v5_0_6_checkpoint.lock.json"
REGISTRY = ROOT / "tests/parity/declared_core_driver_contracts_5_0_6.json"
SUPPORT = ["tests/migration_8_2_0/historical_logging.py", "tests/migration_8_2_0/historical_inmemory.py"]
LOCATION_SCRIPTS = ["scripts/verify_declared_core_drivers_5_0_6.py",
                    "scripts/generated_driver_provenance_hardened_5_0_6.py"]
NAMES = ["mutation_debug", "mutation_model_api"]
COUNTS = [120, 1688]
ContractError = helper.ContractError
require = helper.require
digest = helper.digest
git = helper.git


def contracts():
    value = strict_json(REGISTRY.read_text())
    rows = [row for row in value["contracts"] if row["name"] in NAMES]
    require([row["name"] for row in rows] == NAMES and [row["count"] for row in rows] == COUNTS
            and value["runtime_commit"] == RUST and value["generator_commit"] == GENERATOR,
            "The complete original mutation Debug and model family is required")
    original = subprocess.check_output(["git", "show", CPP + ":" + str(REGISTRY.relative_to(ROOT))], cwd=ROOT)
    require(hashlib.sha256(original).hexdigest() == digest(REGISTRY), "The original driver registry changed")
    return rows


def profiles():
    targets = ["teaql_mutation_debug_probe", "teaql_mutation_debug_tests",
               "teaql_mutation_model_api_probe", "teaql_mutation_model_api_tests"]
    tests = ["mutation_debug_contracts", "mutation_debug_rust_parity", "mutation_model_api_contracts",
             "mutation_model_api_rust_parity", "core_mutation_boundaries_rust_parity"]
    module = ["module_" + name for name in tests]
    return [{"preset": "native", "targets": targets, "tests": tests,
             "fixture_closure": sorted(tests + ["parity_declared_core_driver_contracts", "parity_core_model_driver_contracts"])},
            {"preset": "modules_native", "targets": [name.replace("teaql_", "teaql_module_", 1) for name in targets],
             "tests": module, "fixture_closure": sorted(module + ["module_parity_declared_core_driver_contracts",
                "module_parity_core_model_driver_contracts", "module_source_contract_bindings"])}]


def canonical_lock():
    return {"schema": "teaql.cpp.historical_mutation_values_replay.v1",
            "cpp": {"tag": "0.1.0", "commit": CPP},
            "runtime": {"version": "5.0.6", "reference": ".reference/teaql-rs", "commit": RUST},
            "generator": {"reference": ".reference/teaql_code_gen", "commit": GENERATOR},
            "toolchains_lock_sha256": digest(ROOT / "toolchains.lock.json"),
            "registry_sha256": digest(REGISTRY), "support_sha256": {name: digest(ROOT / name) for name in SUPPORT},
            "profiles": profiles(), "location_scripts": LOCATION_SCRIPTS,
            "scope": "Complete unchanged mutation Debug, model API, core mutation boundaries and source-fixture closures; separate from current 8.2.0 indexed values"}


def validate_lock(value):
    require(same(value, canonical_lock()), "The exact historical mutation-values lock is required")
    body = subprocess.check_output(["git", "show", CPP + ":toolchains.lock.json"], cwd=ROOT)
    require(hashlib.sha256(body).hexdigest() == value["toolchains_lock_sha256"], "Historical tools differ")
    return value


def initial_runner_sha256():
    archive = ROOT / "measurements/migration/2026_11_23_rust_8_2_0/historical_mutation_values_initial_runner.py.gz"
    checksum = hashlib.sha256(gzip.decompress(archive.read_bytes())).hexdigest()
    require(checksum == "2bf5d3839d9f43c0c69d0c0f6d69856ae41c59e0e5d3313aef36b1c37c0fe610", "The exact initial runner archive must remain unchanged")
    return checksum


def validate_report(report, lock, evidence, selected_test=None):
    require(type(report) is dict and report.get("schema") == "teaql.cpp.historical_mutation_values_receipt.v1"
            and report.get("status") == "passed" and type(report.get("exit_code")) is int
            and report["exit_code"] == 0, "Historical mutation-values execution is incomplete")
    require(report.get("cpp_commit") == CPP and report.get("runtime_commit") == RUST
            and report.get("lock_sha256") == digest(LOCK) and report.get("runner_sha256") in {digest(Path(__file__)), initial_runner_sha256()}
            and report.get("support_sha256") == lock["support_sha256"], "Historical source identities differ")
    require(report.get("production_source_sha256") == helper.expected_sources(), "Original production source map differs")
    require(all(report.get(name) is True for name in ["production_sources_unchanged", "checkpoint_clean",
            "nested_repositories_absent", "worktree_removed", "owned_directory_removed"]), "Owned original cleanup/integrity is incomplete")
    require(type(report.get("profiles")) is list and len(report["profiles"]) == 2, "Both original frontends are required")
    for row, specification in zip(report["profiles"], lock["profiles"]):
        helper.validate_profile(row, specification, evidence / specification["preset"])
    expected = sorted(name for spec in lock["profiles"] for name in spec["fixture_closure"])
    require(report.get("executed_tests") == expected and report.get("whole_stage_complete") is False,
            "All original checks must execute without claiming current stage completion")
    if selected_test is not None:
        require(selected_test in expected, "Unknown historical mutation-values check")


def install_auditor(directory, checkout):
    audit = directory / "audit"
    audit.mkdir()
    source = '''import atexit, hashlib, json, os, pathlib, sys
roots = [pathlib.Path(os.environ["TEAQL_HISTORICAL_ORIGIN"]), pathlib.Path(os.environ["TEAQL_HISTORICAL_CHECKOUT"])]
seen = set()
active = True
def observe(event, args):
    if active and event == "open" and isinstance(args[0], (str, bytes)):
        path = pathlib.Path(os.fsdecode(args[0]))
        mode = args[1]
        if isinstance(mode, str) and not any(x in mode for x in "wax+"):
            path = path.resolve()
            for root in roots:
                if path.is_relative_to(root):
                    relative = path.relative_to(root)
                    if relative.parts and relative.parts[0] not in {".tools", ".git", "measurements"} and not relative.parts[0].startswith("build_") and "__pycache__" not in relative.parts and path.suffix != ".pyc":
                        seen.add(str(path))
                    break
def finish():
    global active
    active = False
    values = {name: hashlib.sha256(pathlib.Path(name).read_bytes()).hexdigest() for name in sorted(seen) if pathlib.Path(name).is_file()}
    target = pathlib.Path(os.environ["TEAQL_HISTORICAL_AUDIT"]) / ("reads_" + str(os.getpid()) + ".json")
    target.write_text(json.dumps(values, sort_keys=True))
sys.addaudithook(observe)
atexit.register(finish)
'''
    (audit / "sitecustomize.py").write_text(source)
    return audit, {"PYTHONPATH": str(audit), "PYTHONPYCACHEPREFIX": str(directory / "bytecode"),
                   "PYTHONDONTWRITEBYTECODE": "1", "TEAQL_HISTORICAL_ORIGIN": str(ROOT),
                   "TEAQL_HISTORICAL_CHECKOUT": str(checkout), "TEAQL_HISTORICAL_AUDIT": str(audit)}


def validate_audited_reads(audit, checkout):
    records = sorted(audit.glob("reads_*.json"))
    require(bool(records), "Actual original Python source reads must be observed")
    inputs = {}
    tracked = set(git(checkout, "ls-files").splitlines())
    for path in records:
        for name, checksum in strict_json(path.read_text()).items():
            source = Path(name)
            if source.is_relative_to(ROOT):
                relative = source.relative_to(ROOT)
                require((checkout / relative).is_file() and (ROOT / relative).is_file()
                        and digest(checkout / relative) == checksum == digest(ROOT / relative),
                        "An origin-bound historical reader consumed changed input: " + str(relative))
                inputs[str(relative)] = checksum
            else:
                relative = source.relative_to(checkout)
                require(str(relative) in tracked and digest(source) == checksum,
                        "An original source reader consumed untracked or changing input: " + str(relative))
    require(set(LOCATION_SCRIPTS) <= set(inputs), "Both location-bound original validators must execute")
    return inputs


def replay(evidence, lock):
    require(not evidence.exists(), "Historical receipts are immutable")
    require(git(ROOT, "rev-parse", "0.1.0^{commit}") == CPP, "The historical tag moved")
    for key in ["runtime", "generator"]:
        reference = ROOT / lock[key]["reference"]
        require(git(reference, "rev-parse", "HEAD") == lock[key]["commit"] and not git(reference, "status", "--porcelain"),
                "Exact clean historical references are required")
    require(shutil.disk_usage(ROOT).free > 10 * 1024**3 and all(os.environ.get(key) for key in ["CC", "CXX"]),
            "Activate locked tools and provide owned build space")
    for variable in ["CC", "CXX"]:
        require(Path(os.environ[variable]).resolve().is_relative_to((ROOT / ".tools/toolchains").resolve()),
                "Use the pinned local compiler paths")
    evidence.mkdir(parents=True)
    owned = Path(tempfile.mkdtemp(prefix="teaql_cpp_historical_mutation_values_"))
    checkout = owned / "checkpoint"
    report = {"schema": "teaql.cpp.historical_mutation_values_receipt.v1", "cpp_commit": CPP,
        "runtime_commit": RUST, "lock_sha256": digest(LOCK), "runner_sha256": digest(Path(__file__)),
        "support_sha256": lock["support_sha256"], "production_source_sha256": helper.expected_sources(),
        "consumer_sha256": digest(ROOT / "tests/migration_8_2_0/historical_mutation_values_contract.py"),
        "profiles": [], "owned_directory": str(owned), "whole_stage_complete": False}
    links, adapters, saved_environment = {}, {}, {}
    attached = False
    started = time.monotonic()
    code = 1
    try:
        with (evidence / "checkout.log").open("w") as log:
            subprocess.run(["git", "worktree", "add", "--detach", str(checkout), CPP], cwd=ROOT,
                           stdout=log, stderr=subprocess.STDOUT, check=True)
        attached = True
        require(not git(checkout, "status", "--porcelain"), "The original checkpoint must start clean")
        links[checkout / ".tools"] = ROOT / ".tools"
        (checkout / ".reference").mkdir()
        for key in ["runtime", "generator"]:
            target = ROOT / lock[key]["reference"]
            links[checkout / ".reference" / target.name] = target
        for link, target in links.items():
            link.symlink_to(target, target_is_directory=True)
        for name in LOCATION_SCRIPTS:
            target = checkout / name
            require(digest(target) == digest(ROOT / name), "Location adapter source must remain byte-identical")
            adapters[name] = (target.read_bytes(), target.stat().st_mode)
            target.unlink()
            target.symlink_to(ROOT / name)
        audit, overrides = install_auditor(owned, checkout)
        saved_environment = {name: os.environ.get(name) for name in overrides}
        os.environ.update(overrides)
        report["observer_environment"] = overrides
        report["location_adapters"] = {name: {"sha256": hashlib.sha256(data).hexdigest(), "restored": False}
                                       for name, (data, mode) in adapters.items()}
        for specification in lock["profiles"]:
            report["profiles"].append(helper.execute_frontend(checkout, evidence / specification["preset"], specification))
        report["audited_input_sha256"] = validate_audited_reads(audit, checkout)
        (evidence / "source_reads.json.gz").write_bytes(gzip.compress(json.dumps(report["audited_input_sha256"], indent=2).encode(), mtime=0))
        report["executed_tests"] = sorted(name for row in report["profiles"] for name in row["executed_tests"])
        code = 0
    except BaseException as error:
        report["error"] = str(error)
        raise
    finally:
        for name, value in saved_environment.items():
            if value is None:
                os.environ.pop(name, None)
            else:
                os.environ[name] = value
        for name, (data, mode) in adapters.items():
            path = checkout / name
            require(path.is_symlink() and path.resolve() == ROOT / name, "Owned location adapter changed")
            path.unlink()
            path.write_bytes(data)
            path.chmod(mode)
            if "location_adapters" in report:
                report["location_adapters"][name]["restored"] = digest(path) == hashlib.sha256(data).hexdigest()
        for link, target in links.items():
            if link.is_symlink() and link.resolve() == target.resolve():
                link.unlink()
        references = checkout / ".reference"
        if references.is_dir() and not any(references.iterdir()):
            references.rmdir()
        report["production_sources_unchanged"] = attached and all(digest(checkout / name) == checksum for name, checksum in report["production_source_sha256"].items())
        report["checkpoint_clean"] = attached and not git(checkout, "status", "--porcelain", "--untracked-files=all")
        report["nested_repositories_absent"] = attached and not any(path != checkout / ".git" for path in checkout.rglob(".git"))
        report["disposable_source_file_bytes"] = sum(path.stat().st_size for path in owned.rglob("*") if path.is_file() and not path.is_symlink())
        if report["checkpoint_clean"] and report["production_sources_unchanged"] and report["nested_repositories_absent"]:
            subprocess.run(["git", "worktree", "remove", str(checkout)], cwd=ROOT, check=True)
        report["worktree_removed"] = not checkout.exists()
        if report["worktree_removed"]:
            shutil.rmtree(owned)
        report["owned_directory_removed"] = not owned.exists()
        if not report["worktree_removed"] or not report["owned_directory_removed"]:
            code = 1
        report.update(status="passed" if code == 0 else "failed", exit_code=code, seconds=round(time.monotonic() - started, 2))
        (evidence / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    from historical_mutation_values_contract import validate_evidence
    validate_evidence(report, lock, evidence)
    print(json.dumps(validate_evidence(report, lock, evidence)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--record-directory", type=Path, required=True)
    parser.add_argument("--check-test")
    parser.add_argument("--reuse-checked", action="store_true")
    args = parser.parse_args()
    lock = validate_lock(strict_json(LOCK.read_text()))
    evidence = args.record_directory.resolve()
    if args.check_test is not None or (args.reuse_checked and (evidence / "report.json").exists()):
        from historical_mutation_values_contract import validate_evidence
        result = validate_evidence(strict_json((evidence / "report.json").read_text()), lock, evidence, args.check_test)
        print(json.dumps(result))
    else:
        replay(evidence, lock)


if __name__ == "__main__":
    main()
