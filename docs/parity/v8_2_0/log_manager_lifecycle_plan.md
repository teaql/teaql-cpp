# Current LogManager lifecycle qualification

This continues the [standalone migration](standalone_logging_plan.md) and the
complete [8.2.0 plan](../../migration_8_2_0_plan.md). The preceding 60-case
public-API checkpoint does not establish shutdown or reentrant-close safety.
Preserve its frozen evidence, all original sources and the existing old logging
fixtures. Their historical registration transition remains separate work.

## Responsibilities and implementation

- Default RuntimeLogger cache entries own no logger. Use the existing checked
  ResourceBorrow for native resources rather than weakening ArenaBorrow's
  ordinary object rules. Kernel quiescence may use a live resource before its
  destructor runs; no borrow remains valid after owner reclamation.
- Permit synchronous default logger lookup/initialization during trusted Global
  quiescence. Existing Arena rules make late diagnostics private cleanup payloads,
  not new public identities. Logger initialization must finish before cleanup;
  it starts no asynchronous work and preserves failed-cache state.
- Check the owner thread before touching LogManager policy/once state, including
  silent/off paths. Reject foreign, closed and non-runtime scratch scopes before
  policy decisions or output.
- Keep a stack-owned quiescence guard while an open Context's synchronous log
  operation uses its memory. Reentrant closure must stop before reclamation.
  During an existing close callback, do not register new work: that callback
  already precedes destruction and cannot reenter reclamation.
- Keep ordinary/default logger output, independent sensitive output and the
  acknowledgement warning distinct. Guards must cover writes and warnings;
  fail-open output must not swallow a lifetime violation.

## Required evidence

1. Add a separately versioned native fixture using valid 8.2.0 logger options.
   Verify warning domains/poisoning, foreign/closed scratch rejection, repeated
   User reclamation without Global growth, dead native resource rejection and
   owner-thread enforcement even when output is disabled.
2. Verify User and Global quiescence with actual audit records, native destructor
   sentinels and an upstream allocation counter. Include a cold Global logger
   initialized only inside its final callback, with no new public identity and
   zero live upstream bytes after application destruction.
3. On native glibc, use controlled stdio writer callbacks to request closure
   during ordinary SQL/audit, sensitive SQL/audit, a warning and Global output.
   A dedicated terminate marker/exit must prove rejection before reclamation.
   The unfixed writer exits immediately if closure returns, avoiding further
   access to reclaimed memory. This test transport is not a runtime dependency
   or a claim about physical-device execution.
4. Retain unfixed regression results; then run the current checks and the prior
   60 standalone / 24 Context observations under native and ASan/UBSan. Final
   leak scanning stays disabled. Preserve complete statuses and exact source
   transitions. Do not count obsolete failing historical fixtures as passing.
5. Qualify the native acceptance wrapper and validators directly/imported under
   ordinary and optimized Python, with invalid contracts rejected before any
   candidate execution and explicitly owned temporary output cleanup.

The immutable historical observer/complete logging CLI replay, explicit human
SQL formatter additions, wider fault/common-constructor audits, module/installed
consumer refresh and all other M0-M7 requirements remain open.
