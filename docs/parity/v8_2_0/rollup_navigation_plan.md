# Roll-up navigation runtime continuation

Continue M1 from `query_provenance_checkpoint.json`. Rust remains locked at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`; Generator 4.3.0 is unchanged.
The preceding checkpoint qualifies diagnostic/key components, not these owners.

## Exact source responsibilities

The source functions are `request::rollup_navigation_membership` and
`request::clear_rollup_navigation` in `teaql-core/src/request.rs`. The first
constructs real subquery membership, including its ID projection, before tagging
the query with immutable navigation provenance. Clearing validates the complete
statistical query graph before changing the outer filter.

Only a subquery carrying matching navigation origin is removable. Identical
business membership without that origin, different relations and independent
predicates remain. The original rewrite treats absent eligibility as TRUE inside
OR, NOT and operand positions, using the supplied identity's non-NULL expression.
AND removes absent members and preserves its zero/one/many-result distinctions.
Rewrite depth and graph-validation errors must preserve original precedence and
leave the source filter unchanged on rejection. Do not infer ownership from
descriptor names, SQL text or equality of AST payloads.

## Runtime-first sequence

1. Observe actual public locked-source constructors and clearing on literal
   common inputs. Include all Boolean/operand forms, equal business membership,
   unrelated navigation, repeated clearing, nested query positions and the two
   graph-size and expression-depth admission, including error precedence. Retain
   complete query Debug and exact errors; do not fabricate a state to reach a
   private rewrite guard already dominated by public preflight.
2. Implement the Core request helpers with explicit destination memory and the
   established Context ownership rules. Reuse statistical graph admission and
   existing expression constructors. Introduce no query-private arena, global
   state, extra ownership domain, third-party dependency or generator edit.
3. Qualify native behavior and relevant ownership/expiry regressions. Keep input,
   observation and original-receipt validation unconditional under optimized
   Python. Preserve historical expectations and all prior source checkpoints.
4. Freeze the functional implementation before adding module exports. Qualify
   import consumers in a separate transition that preserves function bodies.
   Directory moves remain outside this work.
5. Exercise actual trusted Context execution with SQLite and application-owned
   Policy. Prove that navigation tagging supplies no authorization bypass, that
   rejected request/input paths perform no protected I/O, and that independent
   business predicates survive clearing. Distinguish these integration results
   from pure Core rewrite observations.

## Remaining owners

Complete 5.0.6 query-shape observer routing still needs its complete original
fixture closures and qualified registration. The 88-file literal impact inventory
is an audit input containing aliases, not a substitute for execution. Generated
navigation adapters belong to M6 after the runtime mechanics qualify. This plan
does not close M1 or any other unfinished M0/M3/M5/M6/M7 exit.

Use native affected tests by default. ASan/UBSan is appropriate where new copying
or asynchronous cleanup changes lifetime behavior; leak scanning stays disabled.
Use actual imports when adding exports. No MIPS/physical-device or release
qualification is implied. Reuse stable profile directories and remove consumed
owned original/probe outputs after preserving compact evidence.
