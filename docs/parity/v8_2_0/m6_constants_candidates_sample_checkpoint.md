# Combined constants, candidates and sample checkpoint

Eleven complete generated SQLite workflows match the locked Generator 4.3.0 /
Rust 8.2.0 execution in native C++. This qualifies the initial combined model in
the [full continuation plan](m6_constants_candidates_sample_plan.md). The full
constant, scalar/temporal, configuration and sample matrix, M6 and M7 remain open.

## Executed responsibilities

The model contains a Tenant root, three OrderStatus constants, Document and
human-category Person objects with constant and scalar candidates, a nullable
tag, and dependent Entry objects. Each scene executes real generated runtime
assembly, two schema/bootstrap calls and actual generated Q/model/E reads.

The comparison retains every stored column at both schema boundaries, before
sample generation, after each sample call and at completion. It also retains
the complete reports, 969 Policy plans, 1,130 safe audits and 137 loaded candidate
E reads. It compares values, versions, error text, intent, attribution and order,
rather than only generated counts.

| Scene | Observed behavior |
| --- | --- |
| Tiny | Creates 40 Documents, 40 People and 20 Entries. |
| Repeat | Two Tiny calls create 80 Documents, 80 People and 40 Entries; sample generation appends records. |
| Reconcile | Repeated bootstrap corrects a drifted constant name. |
| Missing root | Reports required root/dependent skips and creates no business objects. |
| Missing or deleted constants | Reports missing constant/dependent pools and creates no business objects. |
| Denied Document | Returns the Policy error before the first sample write. |
| Denied Person | Retains 40 committed Documents and stops before Person/Entry writes. |
| Failed Document insert | Returns the SQLite error with no sample rows committed. |
| Failed Entry insert | Retains 40 Documents and 40 People committed before the failing Entry. |
| Small | Creates 200 Documents, 200 People and 100 Entries. |

The generated application methods use C++ lowerCamelCase and the Context-bound
`Q` entry. No handwritten query or persistence implementation substitutes for
the generated runtime path.

## Observation corrections and clocks

The initial observer attempted to read the same SQLite connection from a schema
audit callback, causing a lock wait. Both task-owned probes were stopped and
reaped; their source preimages, compiler results and phase diagnostics remain
retained. The corrected observer records complete audit events without database
reentry and reads rows after public operations return. The locked SDK was not
modified. The first C++ compilation also retains its corrections to borrowed
AsyncOperation results and the actual ExpressionEvaluation interface.

Raw evidence keeps actual bootstrap audit epochs and the enclosing start/end
epochs of every scene. The comparator requires positive integer epochs,
enclosing bounds and nondecreasing bootstrap event times before projecting only
those independent clock instants. Every non-clock field remains exact. Ordinary
and optimized Python controls exercise direct and imported validators, changed
original evidence, invalid actual clock inputs, valid independent clock shifts,
and preservation of business scalar types and bootstrap attribution.

## Memory measurement boundary

The complete collector exhausted the default 64 MiB budget during the repeat
scene. That failed receipt is retained. Only this measurement harness explicitly
configures a 512 MiB per-User cap and 640 MiB live-User cap. Production defaults
are unchanged.

| Complete collector scene | Peak single User arena bytes before result copy |
| --- | ---: |
| Tiny | 61,288,064 |
| Repeat | 137,901,952 |
| Small | 310,283,072 |

The observed application-wide live-User peak is 337,520,448 bytes. These figures
include runtime execution and the collector's retained reports, complete Policy
and audit projections, snapshots and candidate reads. They do not isolate runtime
allocation costs or qualify an edge deployment footprint. The growing arenas
are released with their Contexts; the receipt retains object counts and phase
measurements instead of assuming that row counts measure memory cost.

## Retained evidence

All receipts are under `measurements/migration/2026_11_23_rust_8_2_0/`:

- `m6_generated_catalog_sample_callback_original.json` and its worker retain the
  successful unchanged original compiler execution and all eleven raw outcomes.
- `m6_generated_catalog_sample_emission.json` seals the separate C++ emission;
  `m6_generated_catalog_sample_native_budgeted.json` retains successful native
  compilation/execution, both complete raw observations and their comparison.
- The earlier wait diagnostics, observer compiler/budget preimages and failed
  receipts remain available. No failed execution is used as a semantic oracle.
- `m6_generated_catalog_sample_oracle_controls_final.json` and its optimized
  counterpart qualify both import paths, including reversed in-bound clock order.
- `m6_generated_catalog_sample_checkpoint.json` binds current observer/gate
  sources, receipts, unchanged production owners and removed disposable artifacts.
- `m6_constants_candidates_sample_inventory.json` records the locked template
  owners and the remaining matrix; its inventory is not semantic acceptance.

No new compatibility exception is introduced. This checkpoint makes no
sanitizer, module, installed-consumer or physical-device qualification claim.
Continue typed constant assignments, scalar and temporal recipes, configuration
carriers/failures, topology, inherited and Business-ID samples, progress logging
and complete installed/module consumers under the full plan.
