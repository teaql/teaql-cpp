# Roll-up navigation functional checkpoint

Rust 8.2.0 remains pinned at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`.
The [runtime plan](rollup_navigation_plan.md) separates functional changes from
module exports. This checkpoint qualifies the header/native implementation;
module export/import qualification is the next transition. M1 remains open.

## Core behavior

`request::rollup_navigation_membership` constructs actual subquery membership,
installs its ID projection and records the relation as private navigation origin.
Its explicit destination allocator owns the descriptor, nested query and header
copies. `request::clear_rollup_navigation` first admits the statistical request
graph, then removes only matching navigation-owned eligibility from the outer
filter. Equal business membership, other origins and independent predicates stay.

The rewrite preserves zero/one/many AND behavior and uses the original identity
non-NULL expression for removed operands in OR, NOT, functions, binary predicates,
BETWEEN and NULL predicates. Other query positions remain unchanged. Admission
and rewrite finish before the source predicate is replaced; rejected requests
retain their complete original query. Borrowed graph pointers are released before
that replacement. There is no new dependency, allocation domain or shared owner.

## Independent source evidence

The original observer invokes the actual public Rust helpers on unchanged locked
Core. It supplies literal inputs, not a rewrite algorithm. All **493 common
observations** match exactly, including complete compact/pretty query diagnostics,
filter variants, copied-source isolation, errors and both repeated clears.
The original returns 465 successful first clears, 25 expression-depth refusals
and three graph-size refusals. The expression/graph admission runs before
rewriting; the public corpus does not claim to reach a private rewrite-depth
branch already dominated by that admission.

Manifests, lock derivation, source hashes, terminal commands and compressed raw
outputs are retained under `rollup_navigation_original/` in the migration
measurements. Its owned source/target tree was removed (372,702,644 file bytes).
Original receipt pinning and 30 imported corruption controls run under ordinary
and optimized Python. An invalid receipt cannot start the candidate. Probe-only
compile failures and their minimal source/log archives remain separate evidence.

## Context and SQLite integration

Eight fresh SQLite scenarios exercise the existing Context/data-service/SQL/
provider layers. Physical rows distinguish cleared navigation (five schools)
from equal retained business membership or unrelated navigation (four). Clearing
does not bypass root Policy, remove a statistical population's Policy, hide an
invalid relation storage key, or replace an independent request invocation's
identity. Rejection cases execute no protected SQL after fixture initialization.
Execution preserves the reusable source query.

The lifetime regression deletes the original UserContext, rejects its ordinary
header borrow, reads the explicit Global copy and composes/clears a new User query
without changing its sibling. Default PMR allocation is disabled in these C++
observers and regressions. Source-owned results do not gain shared ownership.

Current selected closures pass **45/45 native checks against eight binaries**
and **21/21 ASan/UBSan checks against four**. Leak scanning is disabled. Commands,
complete CTest registrations, executed-command logs, JUnit and binary/source
identities are retained under `rollup_navigation_*_qualified`.

## Unfinished exits

Freeze these functional inputs before adding the two module exports. Qualify an
actual importing consumer while proving the function bodies remain unchanged.
Generated navigation publication and thin camelCase adapters belong to M6.
Complete historical query-shape observer routing, the complete M1 audit and
every other unfinished M0/M3/M5/M6/M7 exit remain active. This checkpoint does
not claim installed delivery, MIPS/physical-router execution or release acceptance.
