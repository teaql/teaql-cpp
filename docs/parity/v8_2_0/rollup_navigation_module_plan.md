# Roll-up navigation module export transition

The parent is `rollup_navigation_source_freeze.json`, following the native
functional checkpoint (493 exact observations, 45 native and 21 sanitizer checks).
Preserve every production input except `teaql_core/src/lib.cppm`. Its only changes
may be two using-declaration exports for the already-qualified request helpers.

Reuse the exact frozen lifetime/ownership regression as an importing consumer,
with `TEAQL_NAVIGATION_MODULE` selecting `import teaql_runtime`. The consumer must
call both helpers, retain explicit Global ownership after actual source Context
deletion, reject an expired ordinary header and isolate copied query bodies.
Register it in the existing supported module profile. No directory move, new
algorithm, generator edit or extra ownership domain belongs to this transition.

Before and after linking/execution, compare all production hashes with the parent
and prove the `request.hpp` and `request.cpp` bytes are unchanged. Retain exact
registration, command, binary and result identities. Source replay and imported
corruption controls must work under ordinary and optimized Python. Keep the
native functional checkpoint and all previous evidence immutable.

This qualifies module availability and execution of the importing ownership
consumer. It does not claim that the complete 493-case corpus was rerun through
an imported observer, complete historical routing, generated navigation adapters,
installed delivery, MIPS execution or full M1/migration acceptance.
