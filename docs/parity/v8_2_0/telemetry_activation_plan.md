# Telemetry callback activation

Continue M5 against the locked Rust 8.2.0 source. The preceding SQL/audit routing
checkpoint is independently retained; the complete M0-M7 objective stays active.

1. Observe the public FailOpenRuntimeTelemetryScope and propagation APIs using
   an application-owned provider. Cover omitted/repeated callbacks, provider
   faults before/after callbacks, business failure, subsequent activation,
   correlation and exactly-once completion/destruction.
2. Preserve the source distinction: operation scopes suppress duplicate
   callbacks; propagation contexts retain their separate polling contract.
   A business exception must leave an operation scope usable for subsequent
   activation, correlation and completion. Keep recursive activation and
   Context-domain/lifecycle protections.
3. Update the common poll owner without copying runtime behavior into generated
   APIs. Preserve the first operation result/error when a provider fails after
   business work. Missing callbacks fall back to one business poll.
4. Qualify exact-source public observations and original telemetry unit tests,
   native Context/resource regressions and relevant ASan/UBSan lifetime checks.
   Validate acceptance inputs unconditionally under ordinary and optimized
   Python, including imported helpers and rejection before candidate execution.
5. Retain initial mismatches, exact parent/child source transitions, compact
   evidence and ownership cleanup. Keep the old 5.0.6 observers unchanged.

This checkpoint does not close classified result scopes, generated observation,
physical statement capture, stream cancellation, optional HTTP/storage contracts,
module/consumer delivery or complete M5/M0-M7 acceptance.
