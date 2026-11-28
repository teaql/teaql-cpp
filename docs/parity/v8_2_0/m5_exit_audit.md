# M5 runtime exit: diagnostics and optional capabilities

This reconciles all ten requirements in [m5_exit_plan.md](m5_exit_plan.md)
against Rust 8.2.0 at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51`.
The machine-readable exit receipt indexes the current executions, component
receipts and production source map. Earlier component reports retain their
original scope; their then-unfinished paragraphs are not current work lists.

## Complete requirement matrix

| Requirement | Production owners and executed evidence | Runtime conclusion |
| --- | --- | --- |
| Application-owned logging | `runtime_logging*.cpp`, RuntimeLogger configuration/IO/privacy/presentation and Context assembly; component, boundary, reconfiguration and routing differentials, actual files/rotation/retention and failure fixtures | JSON/human logging, bounded destination configuration, safe projection, actual file behavior and explicit Global/User ownership retain their distinct responsibilities. No singleton owns Context data. |
| Standalone/cache/shutdown behavior | LogManager and `context/runtime_logging.cpp`; 60 standalone, 24 Context, 45 routing observations plus the sixteen lifecycle scenarios and seven controlled-writer rejection cases | Ordinary and sensitive channels, warning/once state, failed default cache, thread checks, checked resource borrows and shutdown order are qualified independently. Failed ordinary logging preserves business results. Reentrant close is rejected before reclaiming active memory. |
| Human/JSON diagnostics and intent | Existing log formatter and human SQL formatter; 315 shared human observations plus complete request-tree/SQL provenance and privacy comparisons | Comments/purposes/audit reasons remain governed with logging disabled. SQL/trace/request ancestry and masked replayability markers retain the source contract. This is not arbitrary natural-language query execution. |
| Checker/E paths and readable findings | Load-state/location/I18n and Checker owners, canonical vocabulary bridges, finalized mutation consumers; M1/M2/M4 and inherited graph acceptance | NULL/NotLoaded, model/field/member locations, Context language, validation and business wording retain the qualified source owners. Sharing descriptors/ledgers does not erase field identity or authorize client-decoded data. |
| Telemetry and operation observation | Core RuntimeTelemetry SPI, fail-open activation, classified/local logging and operation wrappers; original units, shared activation cases, typed error/move-only/callback-failure fixtures and the new 840-case public corpus | Noop/capability decisions, original results/errors, restored Context and safe SDK attributes are qualified. The exact user-approved list panic cleanup exception remains explicit; no exporter/SDK transport is added. |
| Physical SQL and trusted metadata | Data-service statement telemetry, executor/transaction/cursor owners and metadata factories; real statement/native cursor tests, shared transaction-stream and capture comparisons, retained SQL privacy corpus | Physical statements keep command-specific capture, actual route/privacy metadata, transaction/provider boundaries and cancellation before memory reclamation. A logical root is not a physical-statement count. |
| Generated request/list/stream helpers | Existing runtime Q/execution and observation owners; current native helper/facade checks, 256 stream-capture cases and 840 public observation cases through headers and imports | Nested same/other Context requests, preconstructed public requests, first-poll selection, unpolled/pending cancellation, delivery cardinality and error/panic propagation retain their source boundaries. No generated implementation is rewritten for acceptance. |
| Diagnostic privacy | Safe SQL/audit projection and SDK export owners; 192 shared privacy cases, actual canary/file fixtures and independent warning tests | Credentials/unknown bindings remain protected; controlled plaintext never authorizes arbitrary raw diagnostic output. Readonly metadata and explicit destination copies preserve the trusted source values and ownership. |
| HTTP/object-storage contracts | Core values/errors/streams and Runtime Context/provider/observer/cancellation facades; 180 HTTP and 236 storage shared observations, native lifetime cases and fresh actual imported consumers | Validation, explicit unconfigured failures, exact injected-provider delegation and stream/resource closure are qualified. Built-in network adapters, backend SDKs and external services remain excluded. |
| Current consumers and constructors | Current native 152-check diagnostic selection; registered shared observation checks; twelve constructor modes; refreshed capability/import ABI consumers | Every row above has an implementation and a matching runtime consumer boundary. Wider installed/runtime-generator and full-suite integration remain M7/M6 exits, rather than being inferred from declarations or old receipts. |

## Current executions and remaining stage boundaries

The complete existing native diagnostic families pass **152/152** against
twenty-four binaries. The additive public observation selection passes **4/4
native** and **2/2 actual module** CTest entries. Each frontend compares all
840 cases in ordinary and optimized Python: 808 exact plus 32 declared cleanup
exceptions. The raw candidate observations remain complete.

The [constructor audit](runtime_logger_constructor_audit.md) adds **12/12
native and 12/12 selected ASan/UBSan** entries, each exercising 88 actual managed
upstream failure positions and recovery. It accounts for every six-way factory
and direct constructor path. Zero managed-object quota is distinct from Context
construction when its logger is borrowed from Global; the initial fixture's
four wrong expectations remain separate evidence. No production fix was needed.

Fresh optional-capability and import/ABI consumers add **11/11 module checks**
and repeat all **180 HTTP / 236 storage** observations against the locked
original results. The integrated lookup first found three higher-layer aliases
in the Memory/Async/Core-only lookup. Removing only those misplaced aliases
retains the correct isolated SQL/Runtime checks and every facade export. The
active catalog checker now requires exactly the lower-layer export union and
exactly those three imports, so adding higher imports cannot hide the mistake.
Actual CLI and imported corruption controls run in ordinary and optimized
Python. All 479 production inputs and function bodies remain unchanged by this
lookup/test-only correction.

These current executions complement the earlier component sanitizer and relocated
consumer receipts at their exact recorded source. They do not relabel those
older runs. The new import executions use serial compiler scheduling; parallel
Clang BMI reliability remains an independent M7 build qualification issue.

M0/M1 historical query routing and shared-source guard migration, Generator
4.3.0 adapters/Assist/workspace packaging, complete installed delivery, full
runtime-generator handoff and active lock promotion retain their declared
owners. The private reference test executor stays historical M0/M7 evidence.
SQLite is the sole database backend. No cloud/web/cache integration, network
adapter, GPU implementation, physical router or new release is qualified here.

The exit receipt is
`measurements/migration/2026_11_23_rust_8_2_0/m5_exit_audit.json`.
Its runtime completion does not complete the M0–M7 goal. Keep historical failure
records and the named exceptions; every undeclared observation difference still
fails acceptance.
