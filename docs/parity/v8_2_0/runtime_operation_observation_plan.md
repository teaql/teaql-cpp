# Classified runtime request observation

Continue M5 against the locked Rust 8.2.0 source and preserve the complete M0-M7
objective. Follow the qualified telemetry activation checkpoint.

1. Preserve typed RuntimeError and DataServiceError classification independently
   of error messages. A request owns its local category override; SDK failures
   retain their original error type and safe operation attributes.
2. Preserve the distinct disabled-SDK result path: no operation/entity-name
   factory invocation or SDK scope; one local record after a returned result,
   no fabricated completion for unpolled, cancelled or panicking work.
3. Add the Context-bound classified scope and a common lazy request observer.
   Bind all nested state to UserContext, validate source/work identities, forward
   wakes, and finish native work before releasing its observed resources.
4. Wire query requests around the existing runtime query/relation pipeline and
   mutation requests around all audited Save/ledger entries, including caller-
   owned executors. Keep existing inner query/provider, Fix and transaction
   responsibilities. A mutation request owns validation through commit/audit;
   pending cancellation and business exceptions retain distinct outcomes.
5. Qualify original source classifications and observation behavior, actual
   native query/Save entry points, typed/move-only errors, metadata laziness,
   independent simultaneous requests, native wake/cleanup and logging failure.
   Preserve initial diagnostics and ordinary/optimized corruption controls.
6. Retain exact parent/child source transitions and compact receipts; remove
   owned disposable Rust/replay builds after consumption.

Generated list ownership/suppression, generated stream observation, physical
statement factories/correlation and HTTP/storage capability lifecycles remain
mandatory subsequent work. Their absence prevents complete M5 acceptance.
Historical 5.0.6 observers and prior receipts remain unchanged. No third-party
C++ runtime dependency, SDK or network exporter is introduced.
