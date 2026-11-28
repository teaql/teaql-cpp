# Current generated request state and conversion

This M6b component continues the [runtime adapter plan](m6_runtime_adapter_plan.md)
against the exact Generator 4.3.0 and Rust 8.2.0 references. Its evidence index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_request_state_checkpoint.json`.
It does not close M6 or M7.

## Observed contracts and corrections

Twenty requests are compiled against the unchanged original domain artifact.
Each observation retains the complete Debug output of the bare Core query,
QueryOptions, QuerySelection and consuming `into_query` result. Cases cover
comments, trusted raw SQL and filters, dynamic projections, native count
operations, zero/ordinary/saturating pagination, aliases, unlimited queries,
continuous/ID-set hints, stream configuration, relation loading/filtering,
facets and child enhancements. This observes complete state for those cases;
it is not a claim that every option/configuration branch or hint execution is
qualified.

The first executed comparison exposes two runtime defects. `intoQuery()` returns
only the bare query, losing independent options and child enhancements. Relation
filtering clones only the child's bare query, losing its independent options.
The runtime now applies the complete captured QuerySelection in both paths.
The consuming facade still clears its source wrapper and rejects later access.
The explicit `coreQuery()` snapshot keeps its bare-query meaning. No other
runtime function body changes in this transition.

Generated relation and facet adapters now supply their actual model-specific
native operation names to the existing Core QueryOperation owner. Generic
runtime entry points keep their own names. The adapters supply metadata only;
capture, allocation, matching, execution and scope derivation remain runtime
responsibilities.

## Language-native method correspondence

The agreed [application naming contract](../../query_expression_change_plan.md)
uses C++ lowerCamelCase. QueryOperation records the native API that was called,
as already qualified by the runtime helper-scope contract. The complete raw
original output is retained. Seventeen records match byte for byte. Three have
precisely these method-spelling correspondences:

| Case | Original Rust native method | C++ native method | Debug occurrences |
| --- | --- | --- | ---: |
| Named count | `count_as` | `countAs` | 2 |
| Selected relation | `select_school_with` | `selectSchoolWith` | 3 |
| Facet | `facet_by_school_as` | `facetBySchoolAs` | 3 |

The request-state validator requires every declared original occurrence before
applying that fixed naming correspondence to the expected C++ record. Every
other byte in all twenty records remains authoritative. The receipts retain
both raw original and adapted expected records. This is the established language
naming adaptation, not a Rust correctness exception or a general Debug/log
normalizer. Historical exact statistical/matching observations are unchanged.

## Execution and lifecycle evidence

An actual generated SQLite workflow verifies that child raw-filter options
restrict the parent's matching population, ordinary list execution honors the
generated one-based page API, and converted raw-filter/comment options affect
execution through the existing EntityQuery runtime. It checks consumed-wrapper
rejection, complete child enhancement retention and native relation/facet/count
operation metadata. An escaped request rejects after actual Context deletion;
only a delegated explicit Global deep copy retains the converted nested data.
Every User arena block is reclaimed. Native and selected ASan/UBSan execution
pass, with leak scanning disabled.

Selected Java generation checks pass 98/98. The current Assist now describes
complete consuming conversion, reserve-before-construction failures, supported
SQLite statistical kernels and explicit deferred GBK rejection. A separate
emission proves that the guidance update changes only `ASSIST.md` and its marker
manifest; all generated `lib/` implementation bytes remain identical to the
tested emission.

## Source and gate transition

`m6_request_state_runtime_predecessor.json` retains the 481 preceding C++
production hashes and compressed header preimages before implementation changes.
The active successor admits exactly the two reviewed runtime replacements;
the other 480 production inputs remain unchanged. It scans the complete package
`include/` and `src/` C++ universe and rejects unregistered owners and symbolic
aliases. The old 479-file M1/M3 proofs remain historical inputs.

The active source/registration binding also recognizes the already-qualified
M6 package change: candidate version 0.2.0 and exported CMake version identity.
Reversing exactly those declarations must recover the old pinned root CMake
hash. All other 715 protected acceptance inputs retain their preceding bytes.
Old manifests are preserved; the active result reports actual current hashes.

Direct/imported source controls reject 36 corruptions in each Python mode,
including real owned-tree changes, missing/aliased headers and an unregistered
owner. Direct/imported oracle checks exercise raw and native-name entries,
rejecting 21 shared corruptions per entry plus six native-spelling corruptions
per Python mode. Existing active binding controls also pass in both modes.
No acceptance decision relies on Python `assert`.

Failed attempts remain evidence: the first C++ state probe omitted the request
Debug header; the first successful compilation records the semantic differences;
the first business workflow expected the expired-reference exception for a
consumed wrapper, which actually throws the established `std::logic_error`.
The fixture now checks that explicit consumed-wrapper error. Original sources
and failed receipts are never patched or relabeled.

The compact evidence index records formatting, selected CTest and sanitizer
outcomes and task-owned artifact cleanup separately. Installed/module matching
delivery, live roll-up publication, full inherited views, model JSON, E
diagnostics, complete generated governance/graph acceptance, remaining Assist
and the complete M6/M7 handoff remain required.
