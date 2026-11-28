# Provider-neutral object storage checkpoint

This function-level M5 work follows steps five and six of the
[optional-capabilities plan](optional_capabilities_plan.md) at the exact Rust
8.2.0 / Generator 4.3.0 references. Named-module delivery and complete M0-M7
qualification remain separate requirements. SQLite is still the only database
backend; no storage backend, HTTP transport, S3 SDK or network exporter is added.

## Core and runtime responsibilities

Core owns ObjectKey, PutOptions, ObjectMetadata, ObjectContent, ContentStream,
ReadUrlOptions, ObjectReadUrl, the write/disposition kinds and ten value-free
error codes. Keys use byte-length and Unicode-control validation. Storage header
values use their own nonempty printable-ASCII rule, distinct from HTTP's rules.
Put sizes retain the 64-bit 5 GiB boundary. Read URLs retain bounded whole-second
lifetimes and disposition/filename validation. Debug omits keys, URLs, custom
metadata and content details.

The existing internal teaql_async package supplies the Core byte-stream
protocol. It depends only on teaql_memory, so this adds no dependency cycle,
runtime/provider coupling or third-party library. ContentStream is a move-only,
checked exclusive-consumer handle. Its adoption constructor transfers that
consumer responsibility; retaining aliases to the adopted raw stream is outside
the contract. Reset/destruction closes native work without extending Context
lifetime. A live stream cannot be copied into another Context.

Runtime separately owns the provider, invocation, observer, safe event, receipt
and application facade. Trusted UserContext setup installs managed Global/User
resources. Blank comments fail before missing-provider lookup. Unconfigured
storage returns NotConfigured. Providers receive the full initiating UserContext
and original comment, and return operations in that UserContext. Dynamic inputs
are snapshotted into the initiating Context; unrelated inputs require an explicit
destination copy. A facade remains a checked non-owning Context borrow.

Put, get, head, exists, delete and read-URL operations preserve source delegation
and typed errors. C++ names the Rust delete operation `delete_object` because
`delete` is a C++ keyword. The provider owns backend behavior and put-body size
enforcement. Core validates PutOptions but does not invent a second put stream
length check absent from the runtime source.

Receipts start at first poll and retain safe initiating comment/trace snapshots.
Successful get acquisition transfers its receipt into the returned stream.
Success requires EOF and an exact metadata byte count. Short or oversized
content returns Io; provider stream errors remain typed. The source closes before
telemetry/observer completion. get_bytes additionally bounds metadata and every
append. Dropping an unfinished read records cancelled, including when a provider
unwinds. Receipt completion is exactly once; observer and telemetry failures
remain fail-open.

Only provider acquisition activates the receipt telemetry scope. Content stream
polling deliberately does not reactivate that scope, matching the locked source.
The default stderr observer remains independent of LogManager switches and emits
safe operation/comment/trace/outcome/timing fields. Its C++ output buffer uses
the explicit Context allocator and emits each line together.

Arena-backed value temporaries must be destroyed before their Context closes.
Use `user_context.make<T>()` when the Context must control destruction. Explicit
destination copies propagate through metadata, optional strings and maps.
Checked facade/stream handles can detect actual User deletion while application
Global diagnostics remain alive; these handles never keep the User alive.

## Evidence

All 236 initial and final public observations match the unchanged Rust implementation.
The same owned reference build runs all three original Core/runtime storage
tests successfully. All 794 original Rust files and Cargo.lock remain unchanged.
Only the public probe example and its manifest entry are added to the owned
copy. That directory was removed after collection, reclaiming 458,904,208 bytes.

The initial native selection passed 9/10. Its only failure was a test helper
catching logic_error when the expected expired borrow reports the separate
ReferenceError::Closed type. The test now checks that precise error kind.
The initial log/JUnit and the 236-case comparison are retained.

Final native and ASan/UBSan selections each pass 100/100 CTest entries using
thirty executables and twenty-two pure Python control entries. The selection
retains the qualified HTTP, generated/physical observation, actual-file routing,
SQLite transaction/cursor and other shared asynchronous regressions. Both
profiles bind their exact source inputs, evidence inputs, binaries and JUnit.

Native coverage includes checked provider replacement, User global-allocation
proxies, explicit cross-domain input copies, foreign-domain rejection, default
diagnostics with logging disabled, receipt transfer, source-before-completion,
scope activation, fail-open callbacks and Context deletion. Real native workers
must join before their referenced host bytes are reclaimed. Inner and outer item
publication failures exhaust the Context object quota and verify cancelled
completion after source cleanup. Separate deep-copy checks cover every nested
metadata allocation; expired facade and stream handles do not extend User life.

A separate default-observer regression demonstrated that an application-defined
global numeric locale could replace decimal timing digits. The fallback now
explicitly selects the classic locale. Its regression uses a Context-owned facet,
restores the process setting and requires decimal ASCII digits. The failing
regression, both earlier 100/100 profile receipts, a standalone standard-library
probe and an exact two-file source replay are retained. Final profiles include
the corrected runtime and test. Formatting also has an explicit final checkpoint;
the initial candidate is not relabeled as byte-identical final source.

The Python controls reject fifteen corrupt corpora, thirty-seven receipts and
eleven protocol results both directly and through imported helpers. Six corrupt
CLI receipts must fail before executing a candidate. Original-unit log parsing
has separate corruption controls. Ordinary and optimized Python both pass.
Protocol framing uses LF and preserves valid Unicode separators inside values.

Evidence uses the `object_storage_` prefix under
`measurements/migration/2026_11_23_rust_8_2_0/`. Final native/sanitizer results,
source freezes and exact replay receipts accompany this qualified function-level
checkpoint. The pinned formatter checks all 1,969 handwritten C++ files.
Module-path verification establishes structure/provenance only. Final leak scanning
is disabled. No live storage
backend, physical device, MIPS/QEMU, named-module acceptance, release or full
migration completion is claimed.
