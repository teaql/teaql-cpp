# Shared public operation observation checkpoint

This completes the shared request/list/stream comparison described by
[m5_shared_observation_plan.md](m5_shared_observation_plan.md). It is one
requirement of the complete [M5 audit](m5_exit_plan.md), not a substitute for
file, privacy, physical SQL or optional-capability integration.

The additive original example calls public Rust 8.2.0 entry points at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`:
`UserContext::observe_generated_list`, `observe_generated_stream`, and a real
public `EntityDataService::fetch_all_owned` for ordinary/nested requests. It
does not publish crate-private APIs or copy runtime observation algorithms.
The C++ observer calls the corresponding existing Context/data-service owners.
Scripted business futures/cursors and an injected provider record their actual
polls, requests and releases; earlier actual SQLite and file tests remain
independent evidence.

The complete **840-case** corpus covers SDK noop/enabled selection and changes
after construction, constant/changing diagnostic capabilities, construction
versus first poll, unpolled/pending cancellation, suspension/resume, success,
returned errors and unchanged business panic identity. List/stream publication
counts remain distinct. Nested operations use the same Context, another Context
or an independently preconstructed public request. Ambient activation is checked
after every poll and after all source work is released.

Both C++ header and actual module frontends pass ordinary and optimized
comparisons: **808 exact observations plus 32 approved cleanup exceptions**.
All operation attributes/parents, terminal events, capture decisions, delivered
IDs, provider and business polls, scope releases and cleanup observations are
retained. The [precise lifecycle exception](generated_list_panic_cleanup_exception.md)
changes only one cleanup activation field in the declared 32 cases; requests,
streams and all other fields remain exact. The initial 808/840 result remains
separate evidence.

The original collection preserves every original Rust source and Cargo.lock;
only an example and manifest registration are added in an owned archive. The
successful owned source/build directory was removed after retaining its report,
protocol and all observations, reclaiming 417,495,067 file bytes. An initial
observer compile failure used a nonexistent `ExecutionMetadata::default`; the
correct observer calls its public `unrecorded_query(2)` constructor. No original
runtime method or expected observation was changed.

Current registered acceptance passes **four native CTest entries** and **two
actual module entries**, each with its full fixture closure, exact binary and
input identities. The imported observer is prepared from the unchanged canonical
C++ body; the complete body verifier passes 1,181 consumer/fixture bodies. Its
initial collector omitted the verifier's required `--build-dir`; compilation
succeeded, but that collector correctly failed before comparisons. The fixed
collector and successful continuation retain separate source/log identities.

Direct/imported ordinary and optimized controls each reject 48 malformed
corpora/seals/protocols, ten altered candidate comparisons and 140 widened
exception cases. Complete expected observations have a pinned semantic digest;
neither filtering fields nor resealing a modified expected result is allowed.
No production function, generated domain library, runtime dependency or SDK
exporter changed for this qualification. Source and profiles are indexed by
`measurements/migration/2026_11_23_rust_8_2_0/shared_observation_checkpoint.json`.
