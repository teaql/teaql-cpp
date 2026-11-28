# Historical bare SQL query comparison

The current `sql_query_rust_parity` comparison still runs the 5.0.6 corpus
against the 8.2.0 candidate. Its retained 525/767 result is a failed mixed-version
comparison, not an accepted current baseline. The existing historical query
family does not include this SQL-executor observer.

1. Replay the unchanged C++ 0.1.0 query observer and query unit tests in an
   owned detached checkout. Use the exact retained Rust 5.0.6 and generator
   references, pinned tools, original corpus and complete CTest fixture closure.
   Qualify native and importing frontends independently. Retain original
   commands, source identities, binary identities, JUnit and executed-command
   logs; remove only the replay's disposable outputs after processes exit.
2. Validate the retained source-qualified SQL driver receipt and the new
   original executions with unconditional checks under ordinary and optimized
   Python. The original location-sensitive source validator may run from its
   unchanged origin path; record that exact byte-preserving location adapter.
   Keep historical execution separate from current runtime acceptance.
3. Add an explicit historical route for this observer after its original
   execution is qualified. Preserve current SQL unit/integration execution,
   every unrelated fixture consumer and the preceding routing contracts.
   Capture exact source transitions before editing protected registrations.
4. Run the affected registration/receipt controls and current SQL query tests.
   Record the qualified route and reconcile this specific outstanding item in
   the migration plan. Do not reinterpret the old failure as a pass or change
   original expected results. Full M6/M7 remains a separate exit.
