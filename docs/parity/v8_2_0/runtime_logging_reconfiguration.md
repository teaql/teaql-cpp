# RuntimeLogger reconfiguration checkpoint

This partial M5 step preserves Rust 8.2.0 RuntimeLogger's directly mutable
public configuration through allocator-safe C++ updates. The reference remains
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. The complete M0-M7 migration remains
active; follow the [implementation plan](runtime_logging_reconfiguration_plan.md).

## Interface and behavior

Existing field reads use const views of owned private state. The runtime/kernel
interface adds `set_log_name`, `set_log_format`, `set_path`, `set_max_size` and
`set_max_files`. C++ uses these methods instead of direct public-field assignment
so a moved optional string cannot accidentally retain another UserContext.

Name, format and native-path updates copy into the logger's allocation domain.
Existing configuration borrows are invalid after a mutation or Context close.
Self-borrowing inputs are copied before replacement. Name/format inputs must
represent Rust String's valid Unicode; failed admission leaves prior state.

Assignments preserve observable reference behavior:

- They do not emit another startup event, rename the old destination, repeat
  constructor name/format validation or restrict scalar fields to constructor
  parsing limits. Both unsigned ranges, including zero, remain available.
- A changed format may reject an existing active file before pruning/rotation.
  An unknown format follows the source's first-write/next-write distinction on
  a fresh file. A changed name remains escaped presentation metadata.
- Retargeting uses a native path directly, without directory creation, URL
  parsing or canonicalization. Clearing it restores the original console stream.
- NUL-containing native paths fail output before reaching fopen; the prefix
  filename and its lock remain untouched. Write failures retain their fixed
  value-free diagnostics and do not change business results.

## Access and lifetime

Updates require the allocation owner's thread and exclusive caller access,
as Rust requires a mutable borrow. A shared configuration gate covers each
active write, including record/scratch allocation and presentation. A setter
rejects active-writer overlap; a write overlapping a mutation fails open with
a fixed diagnostic without reading a changing name. The separate I/O gate still
serializes destination access and cross-process file locks retain their role.

Caller-held field views must not race mutation, and asynchronous users must
finish before destroying the owning Context. Native mutex resources do not
extend lifetimes or retain Context payloads. No singleton, TLS-owned data or
additional third-party library is introduced.

## Acceptance boundary

The public observer executes actual Rust field assignment and actual C++ setter
calls. It records every intermediate configuration, write result, output stream
and file/archive. All 84 sequences match, including renamed/escaped metadata,
post-construction invalid formats, complete unsigned ranges, multiple targets,
missing parents, NUL paths and console restoration. The previous 266 + 149
inputs remain separate, yielding 499 retained public observations.

Native tests additionally verify source UserContext destruction after Global
updates, optional-path allocation, self-alias input, foreign-thread rejection,
invalid text and NUL-prefix preservation. One test deliberately pauses a write
inside scratch arena growth: configuration mutation must fail while the write
keeps its original state, then succeed after the joined writer completes.
A second test holds a setter inside Global allocation. A concurrent write must
return false without waiting for the allocation hook, then resume normally
after mutation completes; it must not read a changing configuration name.

Original source tests, focused candidate profiles, ordinary/optimized corruption
controls, exact transitions and lifecycle evidence are retained under
`measurements/migration/2026_11_23_rust_8_2_0/` with the
`runtime_logging_reconfiguration_` prefix. Read qualification JSON/JUnit for
actual profile outcomes: native 35/35, ASan/UBSan 35/35 with final leak scanning
disabled, and 31 unchanged original parent tests plus 14 nested process workers.
Structure/format receipts do not establish semantics.

This is not full RuntimeLogger-module or M5 acceptance. Trusted Context/default
caching, SQL/audit privacy routing, local classified telemetry, generated
list/request/stream ownership, physical SQL export/correlation and cancellation
cleanup remain open. Module exports, installed consumers and the remaining
M0-M7 requirements still need their own acceptance. No new module import,
MIPS/QEMU, external-provider or physical-device result is claimed here.
