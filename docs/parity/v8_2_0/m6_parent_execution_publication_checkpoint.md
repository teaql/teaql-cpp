# Parent execution publication and live target resolution

This M6 component follows the bounded runtime facade checkpoint. It covers
linked execution timing and the compact-row enhancement path against the locked
Rust 8.2.0 / Generator 4.3.0 sources. Generated parent-return APIs, current Assist,
module/installed delivery and the rest of M6/M7 remain separate requirements.

## Original observations and corrected behavior

The original public API supplies twelve full selection observations: purpose
staging, unpolled future creation/drop, list/rows/count/exists/first/one/stream,
and comment refusal. The initial C++ implementation matches five and differs
on all seven executed entries. Execution did not publish parent purpose lineage;
first/one also failed to publish limit one.

A second original public probe uses the real generated SQLite runtime. It creates
an execution future, changes the live School target, then polls the future. Rust
sees the changed target and returns an empty population; the preceding C++ path
returns the old count of two. Full statement comparison also exposes missing
row enhancement, missing outer list limits and an invented cutoff on framework
population queries. Failed attempts and original source preimages are retained.

The corrected linked path checks Context affinity and captures its own local
description plus checked target links when the operation is created. At first
poll it validates intent, stages and commits parent purpose/limit/link state,
resolves the current live targets and freezes that execution's working graph.
Existing service/SQL execution bodies then run against a detached User snapshot.
Unpolled cancellation performs no publication or business work. Publication
precedes graph/lookup failure delivery; comment refusal preserves the previous
publication. Reusable C++ builders keep their own local description unchanged.

This supersedes the earlier C++ call-time target-resolution test. The earlier
facade checkpoint remains an honest predecessor; its SQLite snapshot assertion
is not relabeled as the Rust contract. The maintained regression now checks the
original first-poll target behavior.

## Runtime ownership and row responsibilities

A small runtime owner stores payload and captured links in the User arena. Its
factory captures only checked references and scalar configuration, enforced by a
trivial-copy constraint. Global publication uses explicit copies into the source
domain. Operations neither extend Context lifetime nor create private arenas.
Wake forwarding, cancellation and quiescence delegate to the existing operation
protocol. Context deletion cancels initialized work before reclaiming its memory.

The compact SmartList path now preserves requested object grouping, children,
relations, relation aggregates and continuous pages by routing to the existing
rich row owner. Its ordinary compact fast path remains separate. Outer list
materialization applies the qualified limit; compact framework populations
retain explicit business slices without inventing a 10,000-row cutoff. This
matches `fetch_smart_list_internal`, `fetch_compact_all_internal` and
`enhance_object_group_bys_internal` in the locked runtime. SQL generation,
transport and provider responsibilities remain in their existing layers.

## Qualification boundary

The current checks compare all twelve raw selection records, both actual SQLite
populations and every physical statement. Outcomes in the first corpus project
success/failure or panic text; they do not claim full repository-error diagnostic
parity. The SQLite fixture records parameterized SQL without bind payloads.
No normalization or discarded statement is allowed in the comparison.

Focused lifetime workflows cover unpolled cancellation, one factory start,
pending wake forwarding, completed/cancelled/Context-closed children, explicit
Global publication/rebinding and real allocation failures in both domains.
Native and selected ASan/UBSan workflows pass. Both actual SQLite cases match
every statement and population; all twelve publication records match without
normalization. Twenty preceding request-state observations retain their three
declared native-method spelling correspondences; the ten publication snapshots
and updated facade/lifetime workflow also pass. All 25 affected native CTests
pass. Leak scanning remains disabled.

The evidence index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_parent_execution_checkpoint.json`.
It binds the exact 484 production inputs, direct/imported ordinary and optimized
Python controls, original references, failed attempts and owned-output cleanup.

The sealed source transition retains the 483-input facade predecessor, the
intermediate 484-input implementation and its measured differences. Two existing
runtime headers change and one internal header is added. Historical evidence and
the remaining migration obligations stay distinct from this component.
