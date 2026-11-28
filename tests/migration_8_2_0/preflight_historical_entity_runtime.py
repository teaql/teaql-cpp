"""Inspect the exact original header/module dependency closures without compilation."""
import argparse
import gzip
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

import historical_inmemory as base


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--record-directory", type=Path, required=True)
    args = parser.parse_args()
    evidence = args.record_directory.resolve()
    base.require(not evidence.exists(), "Preflight evidence is immutable")
    registry = base.checked_json((base.ROOT / "tests/parity/entity_runtime_driver_contracts_5_0_6.json").read_text())
    names = [row["native_test"] for row in registry["contracts"]]
    base.require(len(names) == 7 and sum(row["count"] for row in registry["contracts"]) == 4226,
                 "The full historical source project is required")
    evidence.mkdir(parents=True)
    report = {"schema": "teaql.cpp.historical_entity_runtime_preflight.v1",
              "cpp_commit": base.CPP_COMMIT, "profiles": [], "compiled": False}
    owned = Path(tempfile.mkdtemp(prefix="teaql_historical_entity_runtime_preflight_"))
    checkout = owned / "checkpoint"
    links = {}
    attached = False
    try:
        with (evidence / "checkout.log").open("w") as log:
            subprocess.run(["git", "worktree", "add", "--detach", str(checkout), base.CPP_COMMIT],
                           cwd=base.ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
        attached = True
        links[checkout / ".tools"] = base.ROOT / ".tools"
        (checkout / ".reference").mkdir()
        for name in ["teaql-rs", "teaql_code_gen"]:
            links[checkout / ".reference" / name] = base.ROOT / ".reference" / name
        for link, target in links.items():
            link.symlink_to(target, target_is_directory=True)
        for preset, module in [("native", False), ("modules_native", True)]:
            build = checkout / ("build_modules_native" if module else "build_native_current")
            try:
                with (evidence / (preset + "_configure.log")).open("w") as log:
                    result = subprocess.run(["cmake", "--preset", preset], cwd=checkout,
                        stdout=log, stderr=subprocess.STDOUT)
                base.require(result.returncode == 0, "Original preflight configuration failed")
                raw = subprocess.check_output(["ctest", "--test-dir", str(build), "--show-only=json-v1"], text=True)
                document = base.checked_json(raw)
                selected = ["module_" + name for name in names] if module else names + ["parity_entity_runtime_driver_controls"]
                closure = base.fixture_closure(document, selected)
                (evidence / (preset + "_inventory.json.gz")).write_bytes(gzip.compress(raw.encode(), mtime=0))
                report["profiles"].append({"preset": preset, "selected_tests": selected,
                    "fixture_closure": closure, "disposable_build_file_bytes": sum(
                        path.stat().st_size for path in build.rglob("*") if path.is_file() and not path.is_symlink())})
            finally:
                if build.is_dir() and not build.is_symlink():
                    shutil.rmtree(build)
    finally:
        for link, target in links.items():
            if link.is_symlink() and link.resolve() == target.resolve():
                link.unlink()
        reference = checkout / ".reference"
        if reference.is_dir() and not any(reference.iterdir()):
            reference.rmdir()
        report["checkpoint_clean"] = attached and not base.git(checkout, "status", "--porcelain", "--untracked-files=all")
        report["nested_repositories_absent"] = attached and not any(path != checkout / ".git" for path in checkout.rglob(".git"))
        report["disposable_source_file_bytes"] = sum(path.stat().st_size for path in owned.rglob("*") if path.is_file() and not path.is_symlink())
        if report["checkpoint_clean"] and report["nested_repositories_absent"]:
            subprocess.run(["git", "worktree", "remove", str(checkout)], cwd=base.ROOT, check=True)
        report["worktree_removed"] = not checkout.exists()
        if owned.is_dir() and not any(owned.iterdir()):
            owned.rmdir()
        report["owned_directory_removed"] = not owned.exists()
        (evidence / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    base.require(report["checkpoint_clean"] and report["worktree_removed"] and report["owned_directory_removed"],
                 "Original preflight cleanup must complete")
    print(json.dumps(report["profiles"]))


if __name__ == "__main__":
    main()
