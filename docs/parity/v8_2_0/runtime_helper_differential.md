# Public runtime helper differential

The full Rust 8.2.0 / Generator 4.3.0 migration remains the objective. This work
adds direct evidence for the helper ownership implementation; it does not change
the locked references or reduce any M0-M7 exit obligation.

1. Observe public PurposedSelectQuery count derivation and request-adapter
   materialization from shared inputs. Compare execution shapes, retained
   membership, operation descriptors, root/child ancestry and reusable sources.
   Do not access Rust's private diagnostic_source helper from an observer.
2. Exercise public execute_facets through an application-owned TeaqlRuntime
   adapter. Record the actual delegated requests, relation aggregates, trace
   prefixes, nested facet results and typed failures. This is provider-contract
   evidence; a recording adapter is not a SQLite execution claim.
3. Audit statistical membership locations with actual SQLite and trusted Policy
   observations. The locked statistics.rs visits filter expressions, while the
   public query graph also enumerates HAVING, projections and expression order.
   Determine which shapes compile and execute before changing governance. An
   upstream limitation, unsupported shape and an authorization gap are different
   findings; preserve their precise dispositions rather than assuming parity.
4. Bind original observations to exact sources, observer/corpus hashes and
   terminal commands. Qualify candidate comparisons and malformed-input controls
   under ordinary and optimized Python. Keep temporary original checkouts and
   targets explicitly owned, then remove them after compact evidence is retained.
5. Extend real helper execution, typed relation loading, pagination and generated
   observation coverage until the complete applicable scope has direct evidence.
   The existing selected native/sanitizer/module checkpoint remains historical
   evidence at its own source hashes. Complete M3/M5 and M0-M7 stay open.

## Qualified observations

The [checkpoint receipt](../../../measurements/migration/2026_11_23_rust_8_2_0/helper_membership_qualification.json)
records 90/90 selected native tests and 78/78 selected ASan/UBSan tests on one
source freeze: 435 production files and 527 acceptance inputs. The pinned
formatter applies/checks 1,920 handwritten C++ files. Leak scanning remains off.

The public helper corpus matches 468/468 original observations: 412 successful
inputs and 56 explicit errors. It covers count marker eligibility, exact-count
clearing, independent scalar aliases, request adapters, captured child scopes,
local-comment precedence, nested facet delegation and failures. Both observers
use public APIs; private diagnostic-source behavior remains separate original
unit/native evidence. The recording TeaqlRuntime adapter does not execute SQL.
Seven unchanged Rust unit tests also pass, including two telemetry tests that
are not C++ telemetry acceptance.

## Actual SQLite and the source exception

The separate 32-case audit executes through the public runtime and SQLite.
Original/C++ baseline observations match 32/32 before the correction. These
observations preserve the defect rather than silently changing the reference.

| Membership location | Locked original with Kind denial | Corrected C++ |
| --- | --- | --- |
| Filter | Kind is admitted; denial blocks SQL | Same behavior |
| HAVING | Kind is not admitted; SQL executes | Kind denial blocks SQL |
| Projection | Kind is not admitted; SQL executes | Kind denial blocks SQL |
| Expression order | Kind is not admitted; SQL executes | Kind denial blocks SQL |

The [bounded compatibility exception](nonfilter_statistical_membership_exception.md)
keeps 20 unaffected observations exact and qualifies 12 corrected cases. A Kind
restriction changes the MAX(id) population to ID 1001: four School rows match,
the projected membership marks those four rows, ordered membership moves the
nonmember first, and HAVING returns the corresponding four-row group. Denial
and target rewrite return before the physical query. The same existing helper
performs target/route checks, scope derivation and bounded recursion at every
location, including paths introduced by a child Policy.

The traversal is filter, HAVING, expression projections, expression orders and
object-group populations. It applies while preparing a statistical statement or
a statement embedding statistical populations. Ordinary non-statistical controls
remain unchanged in this correction. Root and child Policy ordering is explicit;
this does not claim general authorization of every arbitrary subquery shape.

Normal and optimized Python each reject 26 helper corruption cases, 17
membership corpus/receipt corruptions and all twelve omitted-admission outcomes.
The [source transition](../../../measurements/migration/2026_11_23_rust_8_2_0/helper_membership_source_transition.json)
reconstructs the exact prior function hash and retains its patch. Every compiler
and test process exited before binary identities were collected. No public
module interface changed; this checkpoint does not relabel old import results
as new-baseline module behavior acceptance.

## Artifact lifecycle and remaining work

The two original probes removed 937,643,417 disposable file bytes. Compact
commands, source hashes, ordered observations, mismatch records and final test
receipts remain in the repository. Stable native/sanitize preset outputs are
retained for reuse; shared caches and other sessions were not cleaned.

This closes the selected public helper corpus and non-filter statistical
admission gap. Actual typed relation/pagination helper differentials, additional
stream/cache/cancellation combinations and complete generated observation
ownership remain work, along with numerical kernels, joined inheritance,
metadata allocation, RuntimeLogger/telemetry, generation and full M0-M7 handoff.
