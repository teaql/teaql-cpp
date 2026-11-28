# Statistical SQL compilation and logical result decoding

This is the SQL-owner implementation slice of M3, fixed to Rust 8.2.0
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. It consumes the qualified
[Core statistical plan](statistical_plan.md). The shared compiler, provider,
transport and runtime retain separate responsibilities. No dependency was added.

## Shared SQL owner

`compile_statistical_plan` lowers each layer's unmodified request to a filtered
population CTE. It projects only the required logical fields, preserves physical
column mappings and computes scalar grouping/measure operands before owner
deduplication. The joined population retains every owner identity. Each measure
owner gets a distinct identity-plus-final-dimensions grain before aggregation;
AVG uses its original observations. Parent values are not multiplied by the
number of children.

Parent HAVING, ordering and slicing select completed cells at that parent's
descendant dimension grain, after source filters. They never select just the
first parent ID belonging to a grouped cell. Root bounds apply to completed final
cells. Count results use zero for an empty scalar population; other empty
aggregates retain NULL. Dimension joins use explicit NULL-safe equality.

Result columns have stable internal `__teaql_dN` and `__teaql_mN` labels. The
decoder restores the plan's literal path segments into DTO objects, without
inventing entity IDs or treating a dot inside an alias as another path segment.
It accepts neutral labels and the source's logical-name fallback, rejects
missing/conflicting paths and refuses floating storage for exact Decimal
results. Decimal provider storage and execution remain a separate obligation.

Selected ordering expressions resolve against the completed layer's dimensions
and measures. Matching an unselected or ambiguous source expression fails
explicitly. Selected expression measures retain the exact original operand AST,
including scalar parameters and Identity wrappers.

## Ordinary queries and membership

Ordinary grouping now uses the same grouping transform validation, selects only
grouping keys and retains logical labels for legacy columns. HAVING aliases bind
back to their selected source expressions without rewriting the operands of an
explicit aggregate into nested aggregates. Ordinary statistical ordering uses a
separate selected-result binder. Alias expansion can duplicate parameter
occurrences, so those queries compile fresh instead of reusing an incompatible
cached parameter layout.

Statistical membership projects exactly one declared result key from completed
cells after HAVING/order/page and then removes NULL keys. Layered and expression
membership reuse the enclosing binding sequence and complete registered
compilation metadata. Embedded descriptors must match that metadata. A layered
membership with insufficient metadata fails before database access. The Core
negative-membership helper retains the locked source's ordinary-versus-grouped
NULL admission boundary.

The new field-aware aggregate, scalar-input and bitwise compiler extension
points preserve modeled input typing. Integer operands, scalar parameter bounds,
arity and wrapper limits are checked before rendering a bitwise call. GBK text
domain validation is retained; the default dialect reports unsupported GBK
execution, as the locked generic SQL trait does. The concrete SQLite GBK encoder
remains deferred under the migration plan.

## Allocation and privacy

Compilation metadata is a destination-owned immutable snapshot, local to a
synchronous compiler invocation. Nested scopes restore the previous snapshot on
success and exceptions. Explicit allocator-aware binding copies clone it.
No thread-local registry, hidden cache or shared owner prolongs a Context.
Requests, SQL, operands, parameter policies and decoded values use the explicit
destination. Global retention is an explicit deep copy.

Nested SQL scopes clear the outer scalar binding policy while compiling their
own populations and restore it afterward. HAVING alias binding retains source
field provenance. Unknown metadata remains Unknown unless trusted configuration
declares a policy. Query values stay in independent bindings, including canaries
used by the acceptance tests. This qualifies selected binding provenance, not
the later request-tree/logging migration in M5.

## Verification and boundaries

The shared corpus contains 116 inputs: 106 successful compilations, including
98 real primitive SQLite executions, eight compilation-only extended aggregate
cases and ten explicit rejections. All SQL strings, bound values, field-policy
classifications, decoded rows and errors match the locked Rust observations.
The compiler comparison uses the generic SQL trait with SQLite identifier and
placeholder spelling. It deliberately keeps concrete Decimal/GBK/statistical
provider overrides outside this SQL-owner qualification. The executed primitive
queries go through each language's actual SQLite provider.

The isolated original source selections pass 49/49: 15 HAVING/order tests, four
integer-operand tests and 30 provider roll-up tests. Original tests may exercise
more runtime/provider behavior than this C++ slice implements; that result alone
does not establish C++ parity for those additional responsibilities.

Current native integration passes 51/51, including 14 new SQL contracts,
ordinary/optimized comparison and corruption gates, the preceding Core plan and
public row-engine checks and three query-builder regressions. Selected
ASan/UBSan passes 18/18, including the shared corpus and explicit Context close,
Global copy, decoder and metadata-scope checks. Final leak scanning stays off.
Independent module/import checks pass 3/3 after correcting the isolated test's
allocation resource. The SQL-only consumer, Core plan consumer and existing
mixed-header/export suite pass, with all 1,598 module catalog exports checked.

The original observer's first build used the private Rust module path instead
of its public root re-export. Its failed build and exact fixture are retained.
Production Rust sources were unchanged. Native negative fixtures separately
corrected an invalid field that preceded a cycle error and an undeclared field
policy; the original failures are retained. Neither correction changed runtime
semantics or original expected outcomes. The SQL-only module fixture also needs
the exported Arena for CompactRow layouts; ordinary PMR storage is intentionally
rejected by the existing row ownership contract.

See the [original receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/statistical_sql_original/report.json)
and [native profile](../../../measurements/migration/2026_11_23_rust_8_2_0/statistical_sql_native_profile.json).
Both original attempts removed their disposable source/build trees, retaining
compact reports, logs and inputs. Stable committed CMake directories and shared
caches remain available to the active migration.

The [final checkpoint](../../../measurements/migration/2026_11_23_rust_8_2_0/statistical_sql_qualification.json)
ties these results to 429 current production files and 18 acceptance inputs.
The [format transition](../../../measurements/migration/2026_11_23_rust_8_2_0/statistical_sql_format_transition.json)
retains the original matching candidate hashes and the subsequently formatted
candidate; final native and sanitizer profiles replay the same original corpus.
Pinned formatter apply/check passed for 1,898 handwritten files. The
[artifact lifecycle](../../../measurements/migration/2026_11_23_rust_8_2_0/statistical_sql_artifact_lifecycle.json)
records 772,311,241 disposable file bytes reclaimed across both original runs.
This checkpoint does not include MIPS/QEMU or physical-router execution.

The next implementation must connect the plan to SqlDataServiceExecutor query
and stream dispatch, assemble complete statement metadata, decode every stream
chunk, and prepare/authorize each population through its owning Context before
protected I/O. Exact Decimal storage/collation/aggregation, bounded statistical
and bitwise kernels, joined inheritance and generated delivery remain open.
The complete M0-M7 objective and M3 exit requirements are unchanged.
