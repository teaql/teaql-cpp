# Runtime diagnostics and shared original-snapshot foundation

This follows the [runtime diagnostic plan](runtime_state_debug_plan.md) and the
[governed graph admission checkpoint](inherited_graph_admission_checkpoint.md).
The complete M0–M7 goal remains active. Source-derived Debug qualification here
is separate from safe audit/logging, historical observer routing, indexed
metadata, generated delivery and installed consumers.

The independent unchanged Rust 8.2.0 observer produces 2,208 complete compact and
pretty observations. Cases cover absent/view-qualified subtype tags, cold and
active ledgers, rows, clones, dynamic NULL/text/unloaded values, mutation frames,
deletion, recovery, commit and original-value reads. No output normalization or
exception projection is used. The before implementation matches zero complete
observations; its raw diagnostics and differences remain retained. The corrected
native implementation matches all 2,208 observations.

Core now renders RuntimeSubtypeIdentity. Runtime adds the actual view tag,
source ledger field order and the `symbols: None` representation of named-only
keys. This corpus does not qualify numbered keys or symbol dictionaries; their
M4 ownership and layout contracts remain required.

Runtime loaded originals now share a Context-owned LoadedEntitySnapshot between
the view and ledger. Loading is inline and does not allocate a mutation ledger.
The first clone or ledger attachment promotes the original row without copying
its payload. Its materialized EntitySnapshot is created only on the first
original-value read, and both readers use that cache. Debug inspects the real
cache state without creating it. Public snapshots remain private destination
copies, so a caller cannot mutate the immutable baseline through a returned map.

An explicit cross-Context copy duplicates both row and warmed cache into the
destination, preserving their shared identity inside the destination copy scope.
No reference count, singleton or thread-local state extends the source lifetime.
Context closure destroys registered cached values before arena reclamation.
Checked original reads and Debug reject an expired copied view before touching
the deleted source Context. This is not a claim of safety for arbitrary raw C++
pointers retained after their owner closes.

Four native contracts verify cold-cache behavior, exactly one managed cache
creation across repeated reads, view/ledger sharing, independent returned maps,
replacement of a loaded view, destination retention after actual source deletion,
and expired-view rejection. The managed-object count proves one cache
initialization, not a measured reduction in total RAM or execution time. Broader
COW/indexed values and borrowed Checker/preflight inputs remain M4 work.

The original observer builds a standalone project against the exact archived
sources, retaining every original source, manifest and lock unchanged. Its own
derived lock adds only the already-locked Core dependency to its root package;
all resolutions remain fixed and `--locked --offline` is enforced. The disposable
source/target directory is removed after retaining compressed raw observations,
source identities and commands. Ordinary/optimized imported controls reject
23 malformed/provenance/semantic cases and block invalid provenance before
starting a candidate.

Final relevant native and ASan/UBSan selections each pass 76/76, including the
eight new entries, the retained 53 typed-view and 108 governed graph observations,
and restoration/event/version regressions. Complete source transition and
artifact cleanup belong to `runtime_state_debug_checkpoint.json` under the
migration measurements. Leak scanning is disabled. Existing graph Save, Fix,
Policy, restoration and the explicit recovery exceptions must retain their
independent observations. Old 5.0.6 observers/corpora remain unchanged; their
affected historical execution routes still require complete header/module
qualification. Do not close I3/M3, M4, M6 or the complete migration here.
