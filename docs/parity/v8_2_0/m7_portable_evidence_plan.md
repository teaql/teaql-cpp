# D6: portable, byte-exact migration evidence

The retained migration directory currently occupies about 8.6 GiB. Several
complete original/native JSON records exceed 100 MiB; the largest retained
record is 727,328,669 bytes. Preserve those complete observations, source
snapshots, failures and identity bindings. Do not normalize payloads or replace
large records with summaries.

## Package contract

Implement a development-only standard-library Python tool with three actions:
pack an explicit source snapshot, verify its complete bytes, and restore it to
a new destination. Runtime dependencies and behavior are unchanged.

The package manifest uses relative logical paths. Each file retains its exact
byte count and SHA-256. Fixed raw chunks of at most 32 MiB use content-addressed
gzip objects; repeated chunks share an object. Each object also retains its
compressed hash and size. Empty files remain explicit. Manifest metadata may
have canonical JSON formatting; original file bytes must remain untouched.

Reject duplicate/ambiguous names, absolute paths, traversal, symbolic aliases,
invalid sizes or digests, missing/extra object members and corrupt/truncated
data. Verification streams every object and checks complete reconstructed file
hashes without requiring a writable original checkout. Restoration writes only
to a newly owned destination and never overwrites an existing tree. Temporary
outputs use context-managed cleanup; no shell deletion sweep is needed.

The package records source identities separately from payload-internal absolute
paths. It must not rewrite those historical paths or pretend the original job
ran at the restore location. Reconstructing evidence is not rerunning Rust,
Java, C++ or an external provider.

## Snapshot and acceptance

Do not archive a live build log as immutable evidence. Capture a named immutable
file inventory, verify each included file remains unchanged during packing,
and record explicit exclusions. A subsequent final snapshot must include all
completed D5/D7 evidence before the complete handoff; an earlier archive cannot
claim that future data exists.

Exercise valid and corrupt packages under ordinary and optimized Python,
including imported validation helpers and CLI commands. Cover binary/Unicode
and empty payloads, chunk boundaries, shared objects, relocation, existing
output refusal, traversal, duplicate JSON keys and payload/hash corruption.
Then pack/verify actual retained evidence and measure compressed/retained size.
Keep original files until byte-exact reconstruction and the final dependency
catalog are proven. D1/D2 decisions, D5 execution and D7 baseline promotion
remain independent obligations.

## Layered delivery and development setup

The delivery inventory now verifies that all 26,768 files in snapshot 1 remain
byte-identical in the retained source directory. At that inventory checkpoint,
71 later files add 2,506,027 bytes; 18 raw files exceed 95 MiB. The exact
inventory is `m7_evidence_delivery_inventory.json`. Its active build/replay
outputs remain explicitly mutable, so this is not a final snapshot.

Use a final delta for completed later evidence instead of duplicating the
unchanged 9,157,377,503-byte raw snapshot. A relative-path catalog selects the
latest complete file from ordered immutable snapshots and retains every older
version in its original snapshot. It never edits payload-internal paths or
changes old observations. The initial archive remains independent evidence.

`scripts/evidence_catalog.py` provides this development-only catalog layer over
the existing archive format. `create` binds every snapshot manifest and complete
combined inventory; it does not claim payload verification. `verify` reads all
snapshot payloads, including superseded versions. `restore` writes the selected
complete files to a new tree. `prepare` restores a missing logical evidence
directory or verifies an existing one without overwriting or merging into it.
Locally edited, incomplete, aliased and source-overlapping destinations fail
explicitly. Unrelated existing files are preserved.

After the final catalog and restoration qualify, keep the raw local evidence
available for tests but deliver its immutable compressed objects through Git.
The development instructions must make the explicit preparation step clear
before tests that need restored evidence. Do not change Git visibility or
remove raw data before this handoff is proven. Ordinary runtime installation
must retain its independent source/package dependencies; evidence preparation
does not add a runtime dependency.

Catalog controls exercise layered replacement, unchanged files, binary/Unicode
and empty data, exact CLI restoration, relocation, malformed metadata, manifest
identity, corrupt payloads, existing-output refusal and refusal before mutating
a source snapshot. Both direct/imported APIs and ordinary/optimized Python are
required. These controls and the inventory do not establish final D6 acceptance;
the real final delta, catalog, reconstruction and dependency handoff remain open.

## Settled evidence delta

`evidence_snapshot_2` now retains 594 completed later files: 68,712,826 raw bytes
in 8,626,529 bytes of compressed objects. Every one of the 26,768 files from
snapshot 1 was checked against its complete raw source and remains identical.
The second snapshot was packed, verified and restored into an owned temporary
directory; every restored file matched its complete size and SHA-256. The
staging and restoration copies were removed after verification, reclaiming
137,425,652 disposable bytes.

The [snapshot receipt](evidence_snapshot_2_receipt.json) binds its manifest,
complete selected inventory and explicit live-output exclusions. The complete
native, module and MIPS invocations were still running at this cutoff. Their
live logs/receipts, the integration progress file and later observations must
be included in the final delta. This snapshot does not close D5, D6 or D7 and
does not substitute a summary for any original observation.

## Development preparation entry point

The qualified final [catalog](evidence_catalog.json) selects all 27,489 files
from three immutable snapshots. The final delta adds 127 files containing
37,520,695 raw bytes in 9,722,663 bytes of compressed objects. None of the 27,362
previously packaged files changed. The complete selected tree retains
9,263,611,024 original bytes; all snapshot objects total 385,933,595 compressed
bytes before manifest/catalog metadata.

The [finalization receipt](evidence_finalization_receipt.json) binds the frozen
inventory, final manifest and catalog. All snapshot payloads are verified,
including earlier versions. The existing preparation function restores the
complete tree under a fresh owned checkout; every restored file is independently
read back and matched by size and SHA-256. Preparation also verifies the existing
original tree without overwriting it. Completed staging/restoration outputs
reclaim 9,301,131,719 bytes. The raw local tree remains available to development
gates and is now excluded from ordinary Git addition; the compressed delivery
and catalog remain visible.

Reuse the existing catalog tool before development configuration:

```bash
python3 scripts/evidence_catalog.py verify \
    --catalog docs/parity/v8_2_0/evidence_catalog.json
python3 scripts/evidence_catalog.py prepare \
    --catalog docs/parity/v8_2_0/evidence_catalog.json --root .
```

The first command checks every packaged snapshot, including replaced versions.
The second restores or verifies the exact files required by the development
gates. Neither command executes a retained observation or reruns a compiler.
D6 is qualified. The raw progress file remains a dated observation at the D5
cutoff; subsequent decision and baseline-handoff receipts stay outside that
archived prefix. D1/D2 dispositions and D7 promotion remain independent pending
obligations. Runtime consumers do not need this evidence preparation step.
