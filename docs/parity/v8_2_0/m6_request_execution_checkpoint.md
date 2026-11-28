# Generated pagination, count and hint execution

This continues the [request execution plan](m6_request_execution_plan.md) against
the exact Generator 4.3.0 and Rust 8.2.0 references. The evidence index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_request_execution_checkpoint.json`.
M6 and M7 remain open.

## Current original and generated execution

All 8,448 ordered historical pagination inputs are retained as inputs only.
The authentic dynamic-JSON model changes only its namespace and current symbol
configuration. Fresh original generation, compilation and actual SQLite
execution supply the current expected results. The removed Rust
`execute_for_page` case explicitly uses the current counterpart
`count().page_offset(offset, limit).execute_for_list(context)`.

Another 960 inputs cover full/minimal requests for all four entity families,
ordinary/default/named/aggregate counts, continuous and ID-set hints, zero and
ordinary page geometry, maximum offsets and actual missing-table failures.
Trusted Context setup installs the original/runtime in-memory stores. These
inputs execute twice in the same Context. There are 9,408 inputs, 10,368 actual
calls and 11,968 complete SQL records. Values, totals, aggregation values,
errors and all fifteen SQL fields are compared; both trace vectors remain
complete. The agreed language adaptation changes only 1,408 exact
`execute_for_count()` frames and 320 exact `count_as("business_total")` frames.

The final native generated workflow passes all 9,408 inputs. It uses the same
sealed 115-file C++ generation as the original compiler job. No generator or
generated implementation change is needed. Every result is serialized while
its User Context is alive; actual Context deletion reclaims all User arena
blocks after every input, with the default PMR resource disabled.

## Shared runtime correction

The comparison exposes 60 ID-set inputs, or 120 calls, where a zero-sized or
out-of-range retained page attempts to compile an empty `IN` expression.
Rust instead returns an empty list with the retained set's exact total.

The shared ID-set planner now produces a zero limit and false predicate for an
empty retained slice. The shared enhanced-entity operation recognizes that
proven empty page before opening a row cursor or running relation hydration.
It returns the exact total through the existing list contract. Default and
named count attachment continue through the existing generated-query owner.
The SQL compiler's independent empty-`IN` validation is unchanged.

The source transition binds all 497 current production owners and changes
exactly `id_set_page.hpp` and `enhanced_entities.hpp`. It retains both source
preimages and the preceding failed complete comparison. The active successor
is `request_execution_sources.py`; the predecessor guard remains historical.
The source manifest is explicitly not semantic acceptance by itself.

The actual SQLite regression covers zero size, end-of-set and maximum offsets,
default/named totals, repeated requests and unmodified reusable descriptions.
Native query and ID-set build-lock contracts pass 2/2. The selected query
contract also passes ASan/UBSan 1/1 after its compiler/linker terminate, with
leak scanning disabled. This is focused coverage of the changed empty-page
path, not full-suite sanitizer acceptance.

## Retained quoted-column exception

The unchanged original full Line projection double-escapes its quoted `order`
column. Its SQL either projects the wrong SQLite value or fails typed decoding.
This is the identifier-representation discrepancy covered by the user's
[quoted foreign-key decision](../../quoted_fk_compatibility_exception_5_0_6.md).
Keep the physically correct C++ column identity.

The current witness explicitly identifies 913 inputs and 962 projected SQL
records. Exactly 596 original decoder failures have a successful original
minimal-projection peer with otherwise identical input; those peers supply the
independent ID/version result, total and aggregations. The expected C++ SQL
changes only the exact erroneous token immediately before `AS order_id` in
`sql`, `debug_sql` and `pretty_sql`. Raw originals remain untouched. No C++
result is copied into its own expectation, and no other field is normalized.
The remaining 8,495 inputs retain the complete original result after only the
declared native method spellings.

## Gates and retained attempts

Ordinary and optimized Python each pass direct/imported checks: ten valid raw
oracle checks and 72 corruptions, eight valid quoted-column checks and 58
corruptions, and six valid source checks and 46 corruptions. Numeric JSON types,
order, completeness, every SQL field, exact aliases and source/reference
bindings remain enforced without Python `assert`.

The first observer compile used incorrect Context/allocator constructor
arguments. The next observer preinserted null fields before calling an
insertion-only JSON helper, obscuring real values. Both observer mistakes are
corrected with exact source preimages retained. The subsequent complete native
comparison exposes the real empty-ID-set bug and the separate quoted-column
differences. Failed receipts keep their original failed status.

Formatting, module path/export checks, exact artifact hashes, terminal results
and owned compiler/binary cleanup are recorded in the index. The 115 generated
source files and complete raw evidence are retained. Stable preset builds and
shared dependency caches remain in place.

Generated Top-N execution, independent current generated `executeForPage`
convenience qualification, complete option/configuration and Assist coverage,
inherited source dispositions, pending semantic decisions, historical SQL
routing, portable evidence and final installed/module/M6/M7 delivery remain
required. This native corpus does not claim those broader exits, new MIPS
validation or physical-router execution.
