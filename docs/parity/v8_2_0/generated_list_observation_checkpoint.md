# Generated list observation checkpoint

This partial M5 checkpoint follows the
[generated observation plan](generated_observation_plan.md). Rust 8.2.0 remains
locked at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`, with Generator 4.3.0 at
`2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7`. The retained generated example is a
runtime consumer fixture; its use does not qualify the new generator migration.

## Execution identity and ownership

PollContext now has a separate typed scalar-identity channel. It copies only a
64-bit comparison token, so checking ancestry across Context domains does not
borrow the owning Context's payload. `UserContext::scope_identity()` validates
the Context and exposes its complete Global/User namespace for this comparison.
The existing per-Global `identity()` API retains its meaning. Neither token is a
database ID, generated model slot, resolvable object reference or authorization
capability. The preceding statement-factory borrow restrictions remain active.

Bindings exist only during a business poll and restore on return or exception.
The existing wake/await topology carries them; native notification threads do
not inspect them. Nested lists and overlapping pending operations keep separate
logical roots. No TLS, shared mutable UserContext flag, hidden allocator or
ownership region carries the ancestry.

`UserContext::observe_generated_list` captures its SDK branch when called and
starts a lazy `<Entity>.list` scope. Its SDK path carries physical statement
activation and reports returned list length, independently of `total_count`.
The disabled-SDK branch records one completed local result. Source behavior
uses the generic error type name for this list path; typed RuntimeError and
DataServiceError variant classification remains specific to ordinary requests.
Business error payloads and move-only error identity are preserved.

Queries constructed inside the owned execution suppress their duplicate request
observation. Other Contexts, earlier independently constructed requests and later
queries retain their own observations. Runtime diagnostic query construction
passes the explicit WakeSignal through
`observe_data_service_request_in_context`. Extension code creating observations
during poll must use this entry point to propagate ancestry. The ordinary helper
retains independent-request construction semantics. Suppression cannot bypass
the requirement that an operation belongs to its execution UserContext.

## Application facade and classification

The locked generator's list method is async. EntityQuery therefore defers SDK
branch selection until first poll. List and one/first share the list boundary,
including their typed lookup-failure results. The retained C++ page adapter owns
its count/list sequence as one list; that compatibility entry is not a new Rust
8.2.0 generator feature. Rows retain their ordinary request path, matching the
separate `_execute_for_rows` template. No generated artifact was edited.

The general error-name matcher also adopts 8.2.0 precedence: cancellation,
timeout, authorization, validation, conflict, transport, then provider. Overlapping
names such as PermissionTimeoutError and SqlDeadlineError now select timeout.
This is a source-version transition, not a change to the typed Policy variant's
authorization category or an interpretation of a private error message.

## Evidence and remaining work

Native and ASan/UBSan each pass 35 focused CTest entries. They include the four
new generated-list executions, existing Q/binding/facet and SQL/request checks,
the previously qualified 84-observation activation comparison in both Python
modes, and six pure Python corruption-control entries. The four unchanged
locked Rust ownership/local-result tests pass separately. These are separate
contract observations; no new shared generated-list differential is claimed.

Coverage includes suspension/restoration, nested and overlapping lists,
cross-Global namespace isolation, independent/prebuilt requests, statement
activation, cancellation, business panic, Context closure, move-only destruction,
local output and first-poll facade configuration. The generated fixture executes
real SQLite list and one queries. The original 794 Rust source files remain
unchanged in the owned probe, whose 406,081,320-byte workspace was removed.
The initial native compile diagnostic identified a missing test-only
RuntimeLoggingOptions definition; its log is retained after correcting the
explicit include. Formatting applies/checks 1,954 handwritten C++ files.

Commands, input/binary hashes, exact source replay and outcome receipts are in
`measurements/migration/2026_11_23_rust_8_2_0/generated_list_observation_checkpoint.json`.
Leak scanning remains disabled. Stable preset outputs are retained, and no
unrelated session or shared cache was cleaned.

Generated stream roots, successful entity publication counts and close-time
activation/quiescence still require the next implementation stage. Complete
dynamic metadata/extension boundaries, shared request differentials, standalone
logging, HTTP/storage contracts and M6/M7 delivery also remain required. This
checkpoint closes neither M5 nor the complete migration.
