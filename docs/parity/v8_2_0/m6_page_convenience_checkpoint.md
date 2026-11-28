# Current generated page convenience checkpoint

This continues the [page-convenience plan](m6_page_convenience_plan.md). Its index
is `measurements/migration/2026_11_23_rust_8_2_0/m6_page_convenience_checkpoint.json`.
The exact references remain Generator 4.3.0 and Rust 8.2.0. M6/M7 remain open.

## Original counterpart and actual facade

Generator 4.3.0 does not provide Rust `execute_for_page`. The fresh original
observer explicitly preserves an existing requested count, otherwise calls
`count()`, then applies `page_offset(offset, limit)` and executes the list.
It clones the source request before composing this counterpart.

The fixture retains all 1,408 page inputs from the preceding request checkpoint
and adds 1,920 current combinations. Four entity families, full/minimal loading,
default/named/ordinary aggregate counts, three pagination strategies, five page
geometries, actual provider failures and modifiers before/after purpose execute
5,248 times across 3,328 inputs. The same Context and real in-memory pagination
stores serve both executions of each current input.

The generated C++ observer calls `executeForPage` directly, without adding a
count itself. Complete ID/version results, totals, aggregations, summaries,
facets, list load state, errors and all fifteen fields of 8,064 SQL records
match the defined current counterpart. All source request checks remain true.
The original checks complete Core/options/selection state before and after;
the C++ generated wrapper exposes its Core query after purpose. Separate runtime
tests execute ordinary and named requests again after paging to verify their
options are retained as well.

After the explicit quoted-column exception, the actual C++ results include
2,800 loaded lists, 240 lists retaining the original false load marker for
proven empty ID-set pages, and 2,208 errors without a list load marker. Empty
result data and the independent load marker are not conflated.

## Runtime correction

The first complete C++ comparison differs on 2,192 inputs. The old convenience
uses a separate scalar-count path, omits the default `count` aggregation and
records `executeForCount()` where the current composition records `count()`.

The facade now validates the execution Context and intent before allocating
its composition, copies the Context-bound request, preserves an existing count
operation or adds `count()`, applies the requested page, and delegates to the
existing list execution owner. Default/named counts, ID-set ordering, statistical
values, authorization, diagnostics and asynchronous work use that shared owner.
The ordinary wrapper copy does not extend Context lifetime.

Exactly one of 497 production owners changes: `runtime/entity_query.hpp`.
No generator implementation or emitted library changes are required. The
runtime regression verifies the default count aggregation, preservation of
an existing `business_total` alias, unchanged ordinary/named reuse and execution
after a temporary builder and local composition have expired. Native contracts
pass 1/1, and the selected ASan/UBSan contract passes 1/1 with leak scanning
disabled. Both compiler/linker processes finish before their tests run. All
generated implementation files are byte-identical to the preceding request
SDK; only the marker, native-configuration and source-manifest JSON differ.

## Exact adaptations and gate controls

Raw originals remain complete and unchanged. The agreed native naming rule
adapts exactly 640 complete `count_as` frames to `countAs`; it does not rewrite
the old `executeForCount()` provenance into a passing result. The runtime fix
produces the correct default `count()` operation itself.

The existing [quoted-column decision](../../quoted_fk_compatibility_exception_5_0_6.md)
applies to exactly 254 inputs and 332 full Line projection statements. The
284 original decoder failures use successful original minimal-projection peers
with otherwise identical inputs for the ID/version result and list metadata.
Only the witnessed token before `AS order_id` changes in SQL/debug/pretty SQL.
The other 3,074 inputs retain the complete original result after the fixed native
method spelling correspondence. No other result or SQL field is normalized.

Ordinary and optimized Python each pass ten valid direct/imported oracle checks
and reject 80 corruptions, including all result/SQL fields, numeric JSON types,
order, membership, source bindings, exception aliases and a modified input file.
Direct/imported source-transition controls pass six valid checks and reject
46 corruptions in each mode. Active decisions use unconditional checks.

The initial C++ observer incorrectly requested `selection()` on a purposed
wrapper; that API is constrained to unpurposed wrappers. Its exact failed source
is retained, and the observer now uses the public Core query for its state
check. The later semantic-failure receipt and all predecessor sources also
remain failed historical evidence; they are not relabeled as accepted.

Pinned formatting, source/module catalogs, complete evidence hashes and owned
artifact cleanup are recorded separately. Shared caches and stable preset builds
are retained. Generated Top-N, complete configuration/Assist, inherited source
dispositions and pending decisions, historical SQL routing, portable evidence
and final installed/module/M6/M7 delivery remain required. This component does
not claim a current named-module consumer, new MIPS/device execution or release.
