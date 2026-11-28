# Current generator compiler and metadata foundation

Qualified on 2026-11-26 against the exact Generator 4.3.0 and Rust 8.2.0
commits in `migration_targets.lock.json`. This is an M6 component checkpoint;
M6 and the full migration remain incomplete. Evidence and hashes are indexed
by `measurements/migration/2026_11_23_rust_8_2_0/m6_compiler_metadata_checkpoint.json`.

## Compiler assembly

The independent `cpp_support` producer has a separately versioned current
worker and original-generator bridge. Historical workers, compiler facts and
5.0.6 source gates remain identifiable. The current capability schema is
`teaql.rust_configuration.job.v5`; complete configuration uses
`teaql.rust_configuration.model_generation.v4`. Current formal generation
rejects partial historical configuration. Mixed or unknown reference pairs
remain errors.

The original generator produces Rust source, which is compiled unchanged with
the locked native Rust compiler. Descriptor, scalar and native-symbol/layout
observers use that same artifact. Publication binds model bytes, original
source hashes, compiler/sysroot/linker, Java dependencies and observer hashes.
Model input cannot install trusted compiler capabilities.

The retained first invocation compiled Rust successfully but failed the older
MIR parser on shared-descriptor iterator and direct-getter shapes. The separate
current protocol handles those actual compiler shapes. Ordinary and optimized
direct/imported controls reject 23 altered MIR/inventory inputs and two receipt
corruptions per module. Current worker tests pass 21/21 in each Python mode.
The old parser and its bound history are unchanged.

## Actual generated metadata and behavior

Two freshly compiled original models supply complete metadata. The unchanged
relations fixture covers four independent dictionaries and fifteen fixed
fields. `tests/migration_8_2_0/models/generated_native.xml` derives from the
retained inheritance-graph fixture by enabling shared symbols, renaming its
domain and adding optional Integer/JSON fields. It covers six entities, one
shared dictionary and 39 fixed fields, including two inheritance edges.

Actual compiled C++ matches both complete metadata records: entity/type/table,
property and relation metadata, parent/child links, integer32 and Context-root
constraints, layout revisions, every canonical/query/member/physical-column
identity, loaded position, symbol dictionary and mutation slot. JSON object key
order is immaterial; values and array order are unchanged. Three additional
checks per entity exercise typed identity, changed-ID lookup and preservation
of indexed rows through serialization.

The generated emitter uses one immutable field table per entity. Typed changes
use the compiler-observed mutation identity and optional slot; loaded-state
operations use the distinct query identity. Runtime-field insertion preserves
indexed storage. The initial C++ probe failed because its handwritten observer
dereferenced `Ref<T>`; the correction uses `user_context.get(reference)`. Its
failed receipt remains separate from the successful execution.

The generated native workflow executes a three-level inherited entity through
reserved creation, Context-root Fix, audited joined insertion, list/one/stream,
forward-relation E access, update, stale-version rejection and modeled Integer
range rejection. Rejected writes leave storage unchanged. Actual User deletion
invalidates an escaped expression; an explicit Global copy survives. Native and
selected ASan/UBSan executions pass, with leak scanning disabled. Default
Mutation Policy produces its documented warnings; these runs do not establish
an application-specific authorization policy.

Emitter iteration explicitly replays the sealed original compiler facts; it
does not claim a fresh Rust compilation on every replay. Fourteen corruption
controls pass in ordinary/optimized direct/imported modes. Formal current
generation will be repeated at the final M6 consumer gate.

## Boundaries and remaining work

All 479 runtime production inputs match the preceding qualified runtime
checkpoint. This component changes the independent producer and maintained
probes. It does not establish complete scalar/configuration, query/JSON,
inheritance-navigation or generator parity.

Packaging is the next separate transition: `lib/` implementation, readable
guidance, manifests and markers, then versioned CMake consumers. The selected
next source/package candidate is C++ **0.2.0**; this is independent of Rust's
version and is not a publication. Public C++ 0.1.0 remains immutable.
Editable console delivery, Assist/marker maintenance, explicit runtime source
selection and all M7 exits remain required.

Compiler jobs removed their owned Rust targets and Java bridges after retaining
compact evidence; the two native-metadata jobs removed 361,001,663 and
379,479,560 bytes. Probe executables were removed after successful execution.
Generated source fixtures, failed diagnostics, baseline reports and stable
profile libraries are retained. No shared cache or other session was cleaned.
