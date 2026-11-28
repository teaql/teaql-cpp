# Standalone logging migration

This is remaining M5 work under the complete
[Rust 8.2.0 migration](../../migration_8_2_0_plan.md). The locked source is
`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`. HTTP/storage qualification and
installed module delivery do not qualify these standalone logging entry points.

## Source responsibilities

`teaql-runtime/src/log_formatter.rs` retains LogConfig, LogFormatter,
LogFormatterFactory and LogManager. Ordinary LogManager SQL and audit output
now delegates to `RuntimeLogger::default_logger`; the old banner and direct
ordinary file writer are gone. Sensitive diagnostics retain their own explicitly
selected formatter and destination. Do not merge the two logger abstractions.

| Entry | Required behavior |
| --- | --- |
| Ordinary SQL | Check the cached legacy off endpoint before cloning/projection; apply the cached SQL policy, project safely and delegate to the default RuntimeLogger. |
| Ordinary audit | Apply the cached audit policy; project without plaintext upgrade and build the safe event with the reference's 1,024-byte field bound before delegating. |
| Sensitive SQL | Preserve acknowledgement, SQL policy, legacy off gate, independent endpoint, formatter selection and UTF-8-safe 64-KiB diagnostic truncation. |
| Sensitive audit | Remain independently eligible when the ordinary endpoint is off; require the payload audit level, matching entity, acknowledgement and a nonblank debug destination. |
| Configuration | Keep legacy endpoint/config/formatter caching distinct from RuntimeLogger's environment/cwd-keyed default cache. A later environment change can select another default logger without changing an already cached legacy gate. |
| Explicit human SQL formatter | Preserve the newly included business trace chain and optional request tree as well as the separate physical trace argument. |

Reuse the qualified application-owned default logger, not a process singleton.
Scratch data and privacy projections belong to the supplied live Context; no
request text may be retained in Global state. Logging during quiescence,
initialization errors, fail-open writes, warning initialization, Context expiry,
and explicit cross-application rejection need direct C++ evidence. Rust's
default-cache mutex poisoning is represented by explicit failed state in the
application-owned cache: later default assembly fails without another failure
record, while existing bound loggers and explicit assembly remain usable. The
selected constructor-failure sequence has original and native evidence; wider
allocation faults and teardown behavior still need qualification.

## Implementation and qualification order

1. Collect a new, complete public-API corpus against an unmodified archive of
   the exact Rust source. Exercise actual files/console output, both ordinary
   formats, filtering, privacy, startup reuse, configuration timing, independently
   selected sensitive audit output and failed destinations. Retain initial C++
   differences rather than modifying the reference outputs to match them.
2. Route C++ ordinary LogManager output through the existing default logger and
   retain separate sensitive adapters. Preserve public signatures and allocator
   ownership. Migrate explicit formatter additions separately where needed.
3. Route unchanged 5.0.6 observers and hash-bound logging CLI gates to the
   immutable C++ checkpoint, with full fixture closures and separate current
   checks. A historical 94-case comparison must not require the 8.2.0 runtime
   to emit obsolete ordinary logs. Keep original corpora and gates unchanged.
4. Qualify Context/resource reclamation, closed/foreign scratch rejection,
   default cache reuse and fail-open file behavior with relevant native tests.
   Use ASan/UBSan for ownership/cleanup changes. Add ordinary/optimized Python
   corruption controls, including imported helpers and CLI preflight rejection.
5. Rebuild affected module consumers after function qualification; module
   export and installed-consumer claims need their own fresh evidence. Preserve
   exact predecessor/source transitions and compact original/comparison reports.

Network backends, exporter SDKs, database integrations other than SQLite and
GBK implementation remain outside or deferred under the main plan. Those
decisions do not remove logging, audit, privacy or telemetry responsibilities.
No standalone acceptance, complete M5/M7, release or M0-M7 completion follows
from the reference-corpus step alone.
