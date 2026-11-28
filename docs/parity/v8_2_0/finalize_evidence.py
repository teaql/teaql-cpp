"""Record the final D5 evidence cutoff through the qualified archive/catalog tools."""
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import shutil
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[3]
OUTPUT = Path(__file__).resolve().parent
PREFIX = "measurements/migration/2026_11_23_rust_8_2_0"
SOURCE = ROOT / PREFIX
sys.path.insert(0, str(ROOT / "scripts"))
import evidence_archive as archive
import evidence_catalog as catalog


def inventory(root):
    result = {}
    for path in sorted(root.rglob("*")):
        archive.require(not path.is_symlink() and (path.is_dir() or path.is_file()),
                        "Preserve a regular immutable evidence tree")
        if not path.is_file():
            continue
        name = archive.valid_path(str(path.relative_to(root)))
        before = path.stat()
        checksum = archive.file_digest(path)
        after = path.stat()
        archive.require((before.st_dev, before.st_ino, before.st_size, before.st_mtime_ns, before.st_ctime_ns)
                        == (after.st_dev, after.st_ino, after.st_size, after.st_mtime_ns, after.st_ctime_ns),
                        "A source evidence file changed during inventory: " + name)
        result[name] = dict(bytes=before.st_size, sha256=checksum)
    return result


def main():
    receipt = OUTPUT / "evidence_finalization_receipt.json"
    destination = OUTPUT / "evidence_snapshot_3"
    catalog_path = OUTPUT / "evidence_catalog.json"
    archive.require(not any(p.exists() for p in (receipt, destination, catalog_path)),
                    "Preserve a preceding final archive/catalog attempt")
    progress = json.loads((SOURCE / "m7_integration_progress.json").read_bytes())
    archive.require(progress["d5_qualified"] is True and progress["status"] == "d5_qualified_raw_evidence_frozen",
                    "Freeze completed D5 evidence before final delivery")
    archive.require(shutil.disk_usage(OUTPUT).free > 25 * 1024**3,
                    "Reserve space for the complete owned restoration")
    record = dict(schema="teaql.cpp.m7.evidence_finalization.v1", complete=False,
        started_at_utc=datetime.now(timezone.utc).isoformat(), logical_prefix=PREFIX,
        driver_sha256=archive.file_digest(Path(__file__)), frozen_progress_sha256=archive.file_digest(SOURCE / "m7_integration_progress.json"),
        original_results_rewritten=False, whole_goal_complete=False)

    def phase(name, **fields):
        record.update(phase=name, **fields)
        receipt.write_text(json.dumps(record, indent=2) + "\n")
        print(json.dumps(dict(phase=name, **fields)), flush=True)

    try:
        phase("inventorying_frozen_raw_evidence")
        started = time.monotonic()
        original = inventory(SOURCE)
        previous = {}
        snapshots = [OUTPUT / "evidence_snapshot_1", OUTPUT / "evidence_snapshot_2"]
        for path in snapshots:
            manifest = archive.load_manifest(path)
            previous.update({row["path"]: dict(bytes=row["bytes"], sha256=row["sha256"]) for row in manifest["files"]})
        archive.require(set(previous) <= set(original), "Preserve every previously packaged logical file")
        selected = {name: row for name, row in original.items() if previous.get(name) != row}
        archive.require(selected, "The completed D5 observations require their final delta")
        replacements = sorted(name for name in selected if name in previous)
        phase("staging_final_delta", raw_files=len(original), raw_bytes=sum(v["bytes"] for v in original.values()),
            raw_inventory_sha256=hashlib.sha256(json.dumps(original, sort_keys=True, separators=(",", ":")).encode()).hexdigest(),
            unchanged_predecessor_files=len(previous) - len(replacements), replacement_files=replacements,
            delta_files=len(selected), delta_raw_bytes=sum(v["bytes"] for v in selected.values()),
            inventory_seconds=time.monotonic() - started)
        with tempfile.TemporaryDirectory(prefix="teaql_m7_final_evidence_") as temporary:
            owned = Path(temporary)
            stage = owned / "delta"
            stage.mkdir()
            for name, row in selected.items():
                target = stage / name
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(SOURCE / name, target)
                archive.require(target.stat().st_size == row["bytes"] and archive.file_digest(target) == row["sha256"],
                                "Copy the frozen delta bytes exactly: " + name)
            phase("packing_final_delta")
            manifest = archive.pack(stage, destination)
            archive.require({row["path"]: dict(bytes=row["bytes"], sha256=row["sha256"]) for row in manifest["files"]} == selected,
                            "Publish exactly the frozen final delta")
            snapshots.append(destination)
            phase("creating_combined_catalog", delta_manifest_sha256=archive.file_digest(destination / "manifest.json"),
                delta_objects=len(manifest["objects"]), delta_compressed_object_bytes=sum(v["compressed_bytes"] for v in manifest["objects"].values()))
            combined = catalog.create(snapshots, PREFIX, catalog_path)
            archive.require({row["path"]: dict(bytes=row["bytes"], sha256=row["sha256"]) for row in combined["files"]} == original,
                            "The catalog must select the complete frozen raw tree")
            phase("verifying_every_snapshot_payload", catalog_sha256=archive.file_digest(catalog_path))
            catalog.verify(catalog_path)
            phase("preparing_fresh_checkout_evidence")
            fresh = owned / "fresh_checkout"
            fresh.mkdir()
            catalog.prepare(catalog_path, fresh)
            restored = fresh / PREFIX
            phase("reading_back_every_restored_file")
            archive.require(inventory(restored) == original, "The complete combined restoration must be byte-identical")
            phase("verifying_existing_original_evidence_without_overwrite")
            catalog.prepare(catalog_path, ROOT)
            archive.require({str(p.relative_to(SOURCE)) for p in SOURCE.rglob("*") if p.is_file()} == set(original),
                            "No raw evidence writer may add a file after the cutoff")
            record["owned_disposable_file_bytes_removed"] = sum(p.stat().st_size for p in owned.rglob("*") if p.is_file())
        archive.require(not owned.exists(), "Remove only completed owned staging/restoration outputs")
        record.update(complete=True, qualified_success=True, owned_directory_removed=True,
            snapshots=3, all_snapshot_payloads_verified=True, complete_combined_restore_verified=True,
            development_prepare_entrypoint_executed=True, existing_original_preserved=True,
            finished_at_utc=datetime.now(timezone.utc).isoformat())
        phase("complete")
    except BaseException as error:
        record.update(error=type(error).__name__ + ": " + str(error), qualified_success=False)
        phase("failed")
        raise


if __name__ == "__main__":
    main()
