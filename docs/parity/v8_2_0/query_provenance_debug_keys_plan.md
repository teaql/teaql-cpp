# Query provenance, diagnostics and cache-key alignment

Continue M1 and M0/M7 from the complete M4 checkpoint. Rust remains locked at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`; Generator 4.3.0 remains unchanged.
M4 qualification does not close these query owners.

## Confirmed gaps

Rust `SelectQuery` derives Debug with its private `QueryProvenance` first. That
container retains independent request-scope and navigation-origin capabilities.
The C++ container already carries both, but the current renderer omits it.

Rust aggregation, continuous-page and ID-set normalization clear the relevant
request scope before rendering their keys. The C++ implementations still lack
those calls. Diagnostics and key normalization must change together; retaining
invocation identity in a semantic cache key is not the target behavior.

## Implementation sequence

1. Observe exact locked-source Core diagnostics and complete original private
   cache-key methods through source-bound test harnesses. Preserve all original
   bodies, manifests, source revisions, inputs and terminal execution results.
   Keep public navigation observations separate from private component probes.
2. Render the actual optional provenance and its independent members, including
   raw compact/pretty formatting and empty/present states. Do not manufacture an
   indexed, bound or navigated state for an observer. Preserve privacy projection
   as a separate logging/telemetry responsibility.
3. Clear request scopes at the exact source normalization boundaries while
   preserving navigation and all result-affecting query fields. Audit nested
   expressions, relations, grouping and child enhancements. Do not silently
   erase fields the locked implementation retains. Compare full keys, not only
   equal/not-equal relations between candidate keys.
4. Normalize before unnecessary foreign-domain retention. Values retained in a
   Global destination must be explicit deep copies and must not keep a source
   UserContext alive. Key-only operations should not copy discarded headers
   into Global storage. Query-private allocation regions remain disallowed.
5. Qualify navigation-origin enforcement through actual Context execution,
   including forged/missing origin, relation identity and no protected I/O on
   rejection. Query Debug alone is not execution authority.
6. Preserve every 5.0.6 observer, corpus, expected result and source/hash guard.
   Route affected historical Debug/key families to their exact C++ 0.1.0
   checkpoint through separately qualified registration. Current 8.2.0 tests
   must use new observers and expectations; do not remove provenance from new
   observations to satisfy old expected output.

## Acceptance and lifecycle

Cover absent/request/navigation/both provenance, sibling/request copies, explicit
clearing, nested query shapes, new expression/aggregate variants, readonly and
persistent dynamic selections, independent namespaces/users/active roots and
boundary scalar values. Retain source sorting, deduplication and target-width
behavior. Preserve strict input/error precedence rather than normalizing away
an unexplained reference difference.

Use native affected tests first. Check actual imports and relevant lifetime/
retention paths with ASan/UBSan when those implementations change; leak scanning
stays disabled. Keep source transitions and valid/invalid imported gate controls
under ordinary and optimized Python. Reuse supported profile directories and
remove consumed owned original/probe outputs after compact evidence is retained.
Complete M1/M0/M7 and the full migration remain open until their own exits pass.
