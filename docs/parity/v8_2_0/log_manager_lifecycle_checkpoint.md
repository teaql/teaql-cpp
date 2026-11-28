# Current LogManager lifecycle checkpoint

This selected M5 work follows the
[lifecycle plan](log_manager_lifecycle_plan.md) and preserves the complete
[Rust 8.2.0 migration](../../migration_8_2_0_plan.md). It does not complete
standalone logging, M5, M7 or M0-M7.

## Implemented responsibilities

The application-owned default logger cache now holds checked ResourceBorrow
bindings for native resources. The previous ordinary ArenaBorrow rejected
Global closing before native cleanup began. ResourceBorrow already supports
trusted kernel quiescence and checks registered resource liveness; ordinary
ArenaBorrow's open-Context rules are unchanged. Explicit destruction still
invalidates a cached native logger before any dereference or output.

Default logger lookup and initialization accept trusted Global quiescence while
rejecting a closed owner. Existing Arena rules allocate late diagnostics as
private cleanup payloads, without publishing new reference identities. This
starts no asynchronous work and does not permit new UserContext construction.
Logger cleanup still precedes returning every arena block.

LogManager validates owner threads before policy/once state, including silent
and off paths. It checks scratch scope validity and application identity before
filtering. Its synchronous operations hold stack-owned quiescence guards while
their scratch memory is in use. The acknowledgement warning also guards its
Global owner; the shared audit privacy helper separately guards the supplied
User/Global scratch so direct field projection has the same protection.

Reentrant close cannot reclaim an active operation's memory: the guard rejects
that lifetime violation before destruction. Existing close callbacks do not
register new work; they may finish synchronous diagnostics while their resources
remain alive. Public signatures and separate ordinary, sensitive and warning
responsibilities are preserved. No dependency or external integration is added.

## Executed qualification

Evidence has the `log_manager_lifecycle_` prefix in
`measurements/migration/2026_11_23_rust_8_2_0/`.

- Native and ASan/UBSan each pass 44/44 current CTest entries. Sixteen separately
  versioned lifecycle scenarios use valid 8.2.0 logger options, with two Python
  control entries. The selection also retains Context assembly, standalone
  logging, SQL diagnostic privacy and SQL/audit routing. Final leak scanning
  remains disabled.
- Retained public comparisons pass: 60 standalone, 24 Context, 192 SQL privacy
  and 45 routing observations, repeated under ordinary/optimized Python. Their
  original normalization and explicitly recorded SDK boundaries remain in force;
  these are not new Rust executions or an external SDK qualification.
- User and Global close callbacks write actual audit records before native
  sentinel destruction. The cold Global case initializes its default logger in
  the final callback. Neither case publishes new reference identities. Every
  User block and every byte tracked by the application's upstream allocator is
  returned after cleanup; actual log records remain readable afterwards.
- Repeated User logging releases all request blocks and adds no retained Global
  lookup/payload allocation. Disabled paths reject foreign, closed, generic and
  non-owner-thread scopes before output. Destroying a registered native logger
  invalidates both its Context accessor and cached default use.
- Seven native glibc controlled-writer scenarios cover ordinary SQL/audit,
  sensitive SQL/audit, the standalone warning, direct masked-field warning and
  Global output. A dedicated marker and exit 86 prove rejection before close
  returns. This test transport is not a runtime dependency or MIPS evidence.
- Warning acknowledgement/domain/once behavior and failed-warning state remain
  distinct from fail-open ordinary file writes. Real failed destinations retain
  their files/directories and cannot replace the business result.
- Direct/imported Python validators admit all 16 known contracts and reject
  seven invalid names and 21 malformed outcomes under ordinary/optimized Python.
  Unknown CLI input cannot execute the candidate or publish evidence. Valid
  forwarding, isolated environment/working directories, cleanup and refusal to
  overwrite existing evidence are qualified.
- Pinned formatting application/check passes for 1,976 handwritten C++ files.
  Module-path verification checks structure/provenance only; no new named-module
  or installed-consumer acceptance is claimed.

## Initial failures and retained history

Six unfixed regressions are retained. Warm and cold Global final logging fail;
disabled policy paths accept foreign-thread calls; ordinary audit, the Global
warning and direct field-warning callbacks allow close to return. The controlled
writer exits immediately with 87 after that unfixed return, avoiding further
access to reclaimed memory. The final tests require rejection with 86 instead.
None of the original Rust observations is changed to obtain passing results.

Two preparatory fixture compiler failures are also retained with compact exact
source snapshots: the fixture needed explicit Arena size/upstream arguments and
the complete RuntimeLogger header. These are observer preparation failures, not
runtime acceptance, and were corrected before reproducing the six regressions.

The original old LogManager unit fixture is unchanged. A freshly linked run
still fails because its ordinary defaults use `debug` and `/dev/null`, which the
locked 8.2.0 RuntimeLogger rejects. Current lifecycle evidence uses the separate
versioned fixture; the failed old name is not relabeled as passing. Unchanged
historical logger/formatter observers and the complete hash-bound CLI still need
their isolated checkpoint replay.

Explicit human SQL formatter business trace/request-tree additions, wider
allocation/error-path and common-constructor audits, refreshed module/installed
consumers and all other open M0-M7 requirements remain required. No complete
native suite, MIPS/QEMU, physical-router execution or release is claimed.

All owned case/control directories are removed after their child processes
finish, including the deliberate terminate probes. Stable native/sanitizer
preset outputs remain for reuse. Compact compiler diagnostics, source snapshots,
test logs and exact predecessor/source replay evidence are retained; shared
caches and other sessions are untouched.
