# Telemetry operation activation

This partial M5 checkpoint follows the [activation plan](telemetry_activation_plan.md)
against Rust 8.2.0 at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`.
It follows the qualified [SQL/audit routing checkpoint](runtime_logging_routing.md).
The complete M0-M7 migration remains active.

## Shared execution owner

The operation wrapper now suppresses duplicate provider callbacks before business
work can execute again. A provider that omits its callback, or fails before
calling it, falls back to one business poll. A provider fault after completed
business work cannot replace that result. A provider that catches an unfinished
business callback cannot trigger a hidden second business attempt: the wrapper
reports the incomplete callback instead. Exception text is not a log field.

Business failure no longer disables the operation delegate. The activation guard
unwinds before the exception reaches the caller; subsequent activation,
correlation and completion remain available. Successful or failed completion
consumes the delegate exactly once, including completion attributes. Later
completion calls do nothing and subsequent polling runs without that delegate.
Recursive operation activation and finish-during-activation protections remain.

The common poll helper explicitly selects duplicate suppression for operation
scopes. Propagation contexts retain their independent locked-source behavior,
including repeated polling by a duplicate-calling provider. This distinction is
observable and is not inferred from shared helper implementation. No ownership
domain, SDK dependency or generated application API is added.

## Exact-source observations and lifecycle

The independent original observer is an added Cargo example in an owned archive
of the exact reference. Existing Rust sources are hash-checked unchanged. It
uses public telemetry start/extract/run/finish/correlation contracts and executes
the four original telemetry unit tests. The 84 input combinations cover both
scope kinds, seven provider behaviors, initial business failure and three
completion selections. Completion selection applies to operation scopes;
propagation observations verify their separate activation and destruction path.
The observer captures values, errors, business activation, callback counts,
correlation, completion attributes and destruction. It does not compare panic
messages or install an exporter.

Before the correction, 57/84 observations matched. The retained 27 mismatches
show duplicate business work, retry after a swallowed business exception and
disabled activation/correlation/completion after business failure. The changed
legacy native assertion now follows the new source; the exact old body remains
recoverable from the preceding source checkpoint and replayable transition.
Historical 5.0.6 observers and expected results remain unchanged.

The public comparison uses ready futures in Rust and the corresponding C++ poll
boundary. Existing native telemetry contracts independently exercise move-only
results, pending native work, wake forwarding, cancellation/join before arena
reclamation, Context domain admission and immediate delegate cleanup. That
coverage does not establish the unimplemented generated/physical stream paths.

Acceptance validates receipt schema, revision, source/fixture/corpus identities,
complete case names and typed observations before candidate execution. Ordinary
and optimized Python controls reject 19 corrupt receipts through both direct and
imported validation helpers, reject CLI input before running a marker candidate,
and distinguish boolean values from integers.

Evidence uses the `telemetry_activation_` prefix under
`measurements/migration/2026_11_23_rust_8_2_0/`. Profile receipts and JUnit record
native 79/79 and ASan/UBSan 79/79 against 23 rebuilt binaries per profile.
All 84 public input combinations match exactly; the retained initial comparison
matched 57/84 before the two kernel corrections. The unchanged original also
passes its four telemetry unit tests. These results remain separate from
initial observer-admission diagnostics. Disposable original builds and transition replay directories
are removed after compact evidence is retained. Stable native/sanitizer build
directories are reused; final sanitizer leak scanning remains disabled.

Typed classified result scopes, no-SDK local result observation, generated
list/request/stream poll/cancel ownership, physical statement correlation, HTTP
and storage capability contracts, standalone logger migration and complete
module/consumer delivery remain separate owners. This checkpoint closes neither
M5 nor the M0-M7 objective.
