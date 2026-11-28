# SQL and audit logger routing

Continue partial M5 against Rust 8.2.0 at
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. Keep the complete M0-M7 objective.

1. Preserve the SDK-neutral SQL correlation and rare telemetry payload in the
   data-service layer. Context copies own nested correlation/lineage strings;
   plan templates discard execution-owned state. No shared ownership extends a
   Context lifetime. Add the diagnostic capability/event contracts to the
   RuntimeTelemetry SPI without installing a network exporter.
2. Add RuntimeLogger SQL/audit adapters. SQL is reprojected as safe before output;
   outcomes determine level, available physical trace identity stays attached,
   and elapsed microseconds preserve the source's complete integer range.
   Audit accepts an explicitly safe event. Neither adapter exposes bindings or
   exception text, and destination failure cannot replace a business result.
3. Route Context SQL retention and ordinary output through the bound logger.
   Preserve request-owned intent, request ancestry and unified-buffer ancestry.
   Export safe diagnostics when the telemetry provider requests them even if
   local SQL logging is disabled. The diagnostic event must include scrubbed
   mutation lineage and request tree, exact correlation and bounded numeric
   attributes. Telemetry callbacks remain fail-open and cannot free active
   Context storage.
4. Split safe runtime audit projection from the acknowledgement-sensitive custom
   event projection. Preserve raw/custom sink ordering, rejection, commit-time
   delivery and independent sensitive debug output. Keep the standalone legacy
   LogManager API and its historical evidence distinct from Context routing.
5. Verify actual public execution against the locked Rust source, plus focused
   native privacy, lifetime, diagnostic/callback and output-failure checks.
   Retain complete original observations and ordinary/optimized corruption
   controls. Requalify exact source transitions and preserve failed diagnostics.

Classified local operation telemetry, generated poll/cancel ownership, physical
statement-scope capture, stream lifecycle and full module/consumer delivery are
subsequent owners. This routing checkpoint cannot establish their acceptance.
