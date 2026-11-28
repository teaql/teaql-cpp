# Query diagnostic and cache-key component checkpoint

This continues M1 from the complete M4 checkpoint under Rust 8.2.0 commit
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. Generator 4.3.0 remains unchanged.
The plan is [query_provenance_debug_keys_plan.md](query_provenance_debug_keys_plan.md).
This is a component checkpoint; M1 and the full migration remain open.

## Corrected responsibilities

`SelectQuery` Debug now renders the actual optional `QueryProvenance` first,
including independent request-scope and navigation-origin members. A private
read-only presence accessor distinguishes the container's absence from present
member values. Query copying, identity and public ownership domains are unchanged.

The field audit also found omitted operation diagnostics. Core relation loads,
relation aggregates and object groups now include `operation`. Builder relation
selections, relation aggregates, facets and object groups do likewise. Builder
query options include `page_count_operation` in its original field order.
`QueryOperation` retains its existing diagnostic projection: kind, native method
and alias presence, without emitting the alias/relation payload as operation
metadata. Raw query Debug remains distinct from the privacy-projected logging
and telemetry paths.

Aggregation normalization clears request scopes at each boundary visited by the
original canonicalization. Continuous-page and ID-set keys clear the top-level
scope. Navigation origin and purpose remain. Facet and related-metric requests
are not recursively canonicalized by the locked aggregation helper; their
retained information remains in the key. No additional field is erased to make
keys compare equal.

Normalization copies within the source ownership domain before discarding
headers. A retained canonical shape is then explicitly copied into the requested
destination. Key-only operations retain the output string, without copying
discarded managed request headers into Global. This follows the existing SQL
plan-key ownership pattern and introduces no allocation domain or dependency.

## Independent original observations

`query_provenance_original/` in the migration measurements retains 135 literal
common inputs, raw outputs, observations, manifests, lock derivation, complete
source identities and terminal command results. The standalone observer compiles
the unchanged original Core. It invokes the original public navigation constructor
and includes complete, unchanged private aggregation/canonicalization and
pagination-key methods extracted at exact source boundaries. Its small repository
wrapper supplies only user and active-root identity; it supplies no key algorithm.
These private component observations do not establish provider execution.

Every observed compact, pretty and hexadecimal query, canonical query, full
aggregation key and full hashed pagination key matches exactly. Inputs exercise
absent/root/child/sibling scopes, navigation alone and combined provenance,
explicit clearing, copy identity, recursive query positions, retained facets and
metrics, operation metadata, readonly schemas and persistent dynamic selection,
new expression/aggregate variants, boundary integers and identity namespaces.

The first candidate observations are retained separately. They exposed mismatched
probe construction and incomplete related-type Debug fields. Rust navigation
constructs a real subquery and therefore installs the selected ID projection;
the candidate observer now performs the corresponding construction. Hexadecimal
Debug also uses the original pretty-format flag. No original output was stripped
or rewritten to accommodate the candidate.

## Ownership and admission evidence

Current selected closures pass 21/21 native checks against six binaries, 1/1
actual-import check against one binary and 14/14 ASan/UBSan checks against four.
The current lifetime regression covers real UserContext deletion, expired header
borrows, sibling isolation, explicit Global retention and the Global managed-object
count during normalization. A module consumer imports `teaql_runtime` and executes
the same regression. Selected ASan/UBSan checks cover the changed ownership path;
leak scanning remains disabled. Exact profile commands, linked binary identities,
JUnit and executed-command logs are retained under `query_provenance_*_qualified`.

The consumed original receipt is pinned before candidate execution. Imported
controls reject 37 altered inputs, observations and receipts under ordinary and
optimized Python, including a receipt failure that must not start the candidate.
Acceptance uses unconditional checks.

## Remaining exits

Public roll-up navigation creation/clearing, complete Boolean rewrite behavior
and actual trusted Context execution/admission still require their own source
comparisons and integration evidence. Current diagnostic output cannot authorize
execution or substitute for those checks.

The retained 5.0.6 observers still need complete historical routing. The literal
impact inventory identifies 88 compressed corpus files containing `SelectQuery`
output; this includes aliases and does not count distinct semantic families or
establish their fixture closures. Preserve every corpus and its existing source
guards, execute affected original observers on C++ 0.1.0, and qualify their
registration separately. Do not run old expected Debug/key shapes as acceptance
of the changed 8.2.0 runtime.

Native64 component comparison does not requalify all target-width cases, physical
MIPS execution, installed delivery or generated workflows. Every unfinished
M0/M1/M3/M5/M6/M7 exit retains its owner. No release or full new-baseline acceptance
is claimed by this checkpoint.
