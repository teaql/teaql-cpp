# Current generated matching requests

Qualified on 2026-11-26 as an M6b component. The compact evidence index is
`measurements/migration/2026_11_23_rust_8_2_0/m6_matching_checkpoint.json`.
The exact authorities remain Generator 4.3.0 and Rust 8.2.0 from
`migration_targets.lock.json`. M6 and M7 remain incomplete.

## Runtime and generated responsibilities

Core owns `request::criteria_alternatives_excluding_version`. It splits only a
top-level conjunction and removes direct version criteria for Binary, Between,
IsNull and IsNotNull. Nested Boolean groups, identity expressions, reversed
operands and differently cased names retain their original meaning. Surviving
expressions are explicitly cloned into the destination memory scope. Zero
survivors produce no condition; one remains a single expression; several form OR.

The runtime matching adapter checks Context identity and allocation scope,
captures the complete child selection, resolves its actual model descriptor and
applies the condition. Multiple family alternatives are staged before mutation,
so a foreign later input cannot partially modify the destination. These owners
are new headers; no existing production function body was changed.

Current generated `matchingAnyOf` and `matchAnyOf` use criterion alternatives
for leaf models. `matchingIdsOf` preserves the complete child membership query,
including its conjunction, paging, ordering and options. An inheritance parent
accepts its own model and descendants through a generated `<Model>MatchingRequest`
variant. Family alternatives combine typed ID subqueries with OR. A family
wrapper is also accepted directly by `matchingIdsOf`; a single concrete child
can be used as a one-element family alternative. Empty family inputs add no
restriction. Unrelated models, purposed children and untyped raw queries are
rejected by the generated type contract. Current Assist explains these
semantics separately from historical generation.

## Executed evidence

- An unchanged original compiler artifact produces all 18 observations: thirteen
  Core-helper shapes and five public generated requests. The runtime comparison
  matches all eighteen complete Debug records. Actual generated C++ matches all
  five public request records exactly, including joined child descriptors.
  No Debug normalization or field removal is applied.
- Actual generated SQLite execution distinguishes criterion OR from paged ID
  membership, resolves joined descendants, combines root/deep-child populations,
  accepts the explicit family wrapper and checks empty inputs and the alias.
- A foreign later family input rejects without destination mutation. An explicit
  destination copy executes after the source Context has been deleted. Escaped
  generated requests and family wrappers reject after deletion; all User blocks
  are reclaimed. The workflow passes native and selected ASan/UBSan, with leak
  scanning disabled. The preceding runtime-only workflow also passes both.
- Selected Java generation checks pass 98/98. Complete original-oracle admission
  rejects 21 corruptions through each direct/imported entry in ordinary and
  optimized Python. Both the full eighteen-case entry and the five-case generated
  interface entry validate the complete original corpus before comparison.
- Existing statistical oracle admission still passes its 21 corruptions in both
  Python modes after extracting the shared reference-binding check.

Initial failures are retained: guessed Rust predicate names in the first probe,
incorrect C++ fixture calls in the first runtime comparison, and a workflow alias
comparison made after adding execution intent to only one side. Corrections
change maintained probes or the explicitly described generated API; no original
source is patched and no failed receipt is relabeled as successful.

## Source and delivery boundaries

All 479 preceding production inputs retain their qualified bytes. Two additional
production headers implement this component, and workflow receipts seal their
hashes separately. The fixed 479-file historical source guard is not a complete
inventory of the now-expanded production scope. Header-generated consumers are
qualified here; umbrella/named-module exposure and the active source-contract
successor remain explicit integration work before final delivery.

Probe executables, owned Rust targets and Java bridge directories are removed
after their compact receipts have been saved. Generated source fixtures and
original observations remain evidence. No MIPS or physical-device run, installed
matching consumer, public service deployment or release is claimed.

Full request options, current consuming conversion, ordinary list paging,
live roll-up publication, inherited readonly views, model JSON, expression
diagnostics, complete generated governance/graph workflows and progressive
guidance still require their own acceptance under the
[runtime adapter plan](m6_runtime_adapter_plan.md).
