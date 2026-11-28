# Context-owned live publication kernel

This is the runtime-first publication component of M6. Its evidence index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_publication_owner_checkpoint.json`.
The exact Generator 4.3.0 and Rust 8.2.0 references remain authoritative.
Generated C++ roll-up entry points are not integrated by this component; M6/M7
remain incomplete.

## Preserved responsibilities

The runtime has separate publication state, links, checked handles and an
execution-local resolver. State and nested strings/containers belong to the
selected User or Global arena. Links use typed reference IDs. Copying the
internal publication handle shares its identity without extending Context
lifetime; ordinary Query value copies retain their separately qualified rules.

The resolver freezes each target once, detects cycles and the 64-target depth
boundary, verifies descriptor identity and applies ordinary or statistical
parents through the qualified Core navigation/grouping helpers. It preserves
independent business membership and relation-filter metadata. Rebinding replaces
only the named navigation and grouping. Native operation metadata remains a
separate input. UserContext owner-thread checks replace the Rust helper's shared
heap ownership and mutex access; no mutex-poison behavior is claimed for this
Context model.

Publishing stages a complete selection before replacing the previous state.
Allocation failure preserves the last successful publication. Explicit freezes
resolve and deep-copy into a chosen destination, detaching links. Global live
graphs can be explicitly rebound through another User Context; nested Global
identities are validated and rebound during resolution. Memory-domain and
Context admission occur before graph mutation. No hidden cache, singleton,
shared lifetime owner or query-private allocation region is added.

## Actual reference and candidate evidence

The original generated public API supplies ten complete QuerySelection Debug
records: ordinary state, initial/live/second updates, a frozen clone, a nested
update, statistical parents, navigation rebinding, retained business filtering
and repeated target identity. The new C++ runtime owner matches every record
byte for byte. These are original public generated observations compared with
the runtime mechanic, not acceptance of the generated C++ roll-up facade.

The first model attempted cyclic XML relationships. The locked generator rejects
them with `DomainGraphException`; that model and failure remain evidence. The
valid model retains repeated acyclic relationships. Runtime cycle behavior is
qualified independently, preserving the model validator's actual boundary.

A maintainer-only worker path compiles the unchanged generated
`lib/src/rollup_support.rs` as a Rust test crate and runs all six original tests:
ordinary state, one frozen target per resolution, cycles, statistical parents,
descriptor mismatch and retained relation-filter metadata. It verifies the
complete test listing, zero filtered/ignored tests and unchanged source and
artifacts. Its closure contains the same original domain/Core/Serde artifacts
and the unique compiled Runtime artifact. Neither the model nor public service
can select this maintenance mode. Worker checks pass 23/23 under ordinary and
optimized Python.

The C++ kernel workflow checks those mechanics plus exact 64/65 depth behavior,
atomic cycle/foreign-Context/mixed-domain refusal, live updates, source deletion,
deep User/Global freezes, nested Global rebinding and publication allocation
failure. Native and selected ASan/UBSan pass with leak scanning disabled.
The default PMR resource is disabled during these workflows. User arena blocks
are fully reclaimed.

## Source and admission evidence

The preceding 481 C++ production inputs remain byte-identical. Two new runtime
files add the owner; an exact CMake transition registers only its implementation
source. The current guard scans all 483 C++ production inputs, preserves the
previous source checkpoint and protects every unrelated acceptance input.

Direct/imported source and active binding controls pass under ordinary and
optimized Python. Original-oracle admission rejects 21 shared corruptions and
11 additional private-helper corruptions through each import form in both
modes. The evidence index retains counts, source/artifact hashes, formatting,
build outcomes and owned-output cleanup. Failed receipts remain failed.

## Remaining integration

The runtime facade still needs to connect these owners to successful mutation
publication, raw versus resolved getters, clone freezing, move/marker/purpose
transfer and execution snapshots. Publication must retain its previous state
when a modifier or binding operation fails. Model-specific generated methods
must return the configured parent request and supply relation/type/provenance
metadata, while preserving the source request's live link. Do not duplicate
resolution in generated code.

Actual generated SQLite roll-up workflows, current Assist, named-module and
installed consumers and the complete M6/M7 handoff remain requirements under
the [runtime adapter plan](m6_runtime_adapter_plan.md).
