# Rust 8.2.0 / Generator 4.3.0 final acceptance and handoff

The agreed M0–M7 SQLite/core migration is complete as of 2026-11-29, with
seven explicit compatibility exceptions. Both workspaces now identify the
qualified source baseline in `migration_targets.lock.json`:

| Reference | Version | Exact commit |
| --- | --- | --- |
| Rust runtime | 8.2.0 | `ebbc6c3ef3f241e4f35f4db997944fe31853cc51` |
| Generator | 4.3.0 | `2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7` |

The C++ **0.2.0 source/package candidate remains unpublished**. Public C++ 0.1.0,
the 5.0.6 reference locks, historical sources and their explicit replay routes
remain unchanged. This source handoff does not publish a runtime, deploy the
public generator or Agent Kit, add an external integration, or run a router.

## Requirements and integration evidence

The [migration plan](../../migration_8_2_0_plan.md) retains the agreed scope and
implementation chronology. The [pre-promotion review](prepromotion_requirement_review.md)
maps all stages to their actual requirement audits, generated application and
installed-consumer evidence. The [final reconciliation](m6_exit_reconciliation.md)
closes D1–D7 without rewriting older component checkpoints.

| Exit | Recorded result and practical scope |
| --- | --- |
| M0–M5 runtime/source responsibilities | Complete requirement audits cover source ownership, correctness foundations, governed mutations/lifecycles, statistics/inheritance, indexed metadata/ledgers, diagnostics and injected capability contracts. The reopened message/factory exit is included. Inventory counts are not semantic evidence by themselves. |
| M6 generated delivery | Exact original compiler/configuration assembly; thin typed adapters; progressive Assist; regenerable `lib/`; editable console; source/installed runtime selection; real generated workflows and explicit source refusals. The domain console executes its two tests and twelve complete graph observations in both source and isolated installed-candidate modes. |
| D4 examples and old decisions | Five retained examples pass; the current generated application passes both tests. All five historical JSON/FK/configuration/keyword decisions have explicit current dispositions. The original Rust example failures remain retained. |
| D5 native | Complete 1,759/1,759 checkpoint: 1,071 current/shared checks and 688 historical checks. Later test-only edits retain their actual 18/18, 5/5 and syntax follow-ups; no additional full invocation is claimed. The full generated compiler gate covers 57 positive and 144 negative cases. |
| D5 modules | Complete selected 897/897: 424 current/shared and 473 historical checks. Installed Graph and JSON module consumers execute all twelve and 143 observations. Supported module compilation uses the committed serial preset. |
| D5 MIPS/QEMU | Selected 755/755: 742 current direct, ten current host-driven and three historical MIPS checks, plus the later affected 1/1 example follow-up. This is emulator execution, not physical-device execution or every cross-profile registry entry. |
| D6 portable evidence | Three immutable snapshots retain 27,489 files and 9,263,611,024 original bytes. All payloads and the complete reconstructed tree were verified; preparation also checks an existing tree without overwrite. The compressed objects total 385,933,595 bytes before metadata. |

The [D5 execution report](m7_test_execution_plan.md),
[D6 finalization receipt](evidence_finalization_receipt.json) and
[evidence handoff receipt](evidence_handoff_receipt.json) preserve actual commands,
source epochs, failures, outcomes and cleanup. Earlier sanitizer/lifetime
qualifications retain their component scopes. No new sanitizer run is claimed
for these status/documentation changes; final full leak scanning stays disabled.

## Accepted compatibility exceptions

All seven exceptions have a precise responsibility and evidence boundary:

1. [Statistical membership Policy](nonfilter_statistical_membership_exception.md):
   admit every participating protected population before I/O.
2. [Inherited ID-only updates](inherited_id_only_update_exception.md): skip empty
   non-root update parts while preserving root versions and transaction ownership.
3. [Recovery numeric representation](recovery_numeric_representation_fix_exception.md):
   representation-only I64/U64 differences do not trigger business Fix.
4. [Recovery admission](graph_recovery.md): reject invalid recovery state/version
   before customer Policy and provider access.
5. [Generated-list exception cleanup](generated_list_panic_cleanup_exception.md):
   preserve C++ cleanup within the original Context activation, with exactly the
   declared 32 observation differences.
6. [Inherited sample family IDs](inherited_sample_family_ids_exception.md):
   keep common root allocation/floor reservation. The default Rust failure stays
   retained, separately from the complete 132-input/206-call configured-original
   comparison. Upstream: [#348](https://github.com/teaql/teaql-rs/issues/348).
7. [Prepared graph committed state](prepared_graph_committed_state_exception.md):
   keep committed child intent cleared after audit delivery failure. Only the
   declared `after` state in `en/audit` and `fr/audit` differs; all other fields
   and the other 26 cases remain identical. Upstream:
   [#349](https://github.com/teaql/teaql-rs/issues/349).

The last two choices were explicitly confirmed by the user. Their
[accepted disposition receipt](accepted_inherited_exceptions.json) checks the
full frozen evidence identities and exact prepared-graph differences. The
original strict-comparison failures remain unchanged. Exceptions do not permit
general normalization or a claim that the default Rust execution succeeded.

## Development and source boundaries

Before development configuration, verify and prepare retained evidence:

```bash
python3 scripts/evidence_catalog.py verify --catalog docs/parity/v8_2_0/evidence_catalog.json
python3 scripts/evidence_catalog.py prepare --catalog docs/parity/v8_2_0/evidence_catalog.json --root .
```

Then activate `scripts/toolchains/activate.sh` and use the committed presets as
described in [the development guide](../../development_toolchain.md). Runtime
package consumers do not need the evidence catalog. Header and module frontends
use the qualified candidate; parallel BMI reliability is not claimed.

The [source reconciliation](m6_exit_reconciliation.md) retains exact original
compiler refusals, including inherited Business-ID bindings and unsupported
scalar/configuration cases. A refused original compilation is source-admission
evidence and does not become successful generated runtime behavior. SQLite is
the only database backend. Concrete cloud/cache/web/network adapters, GPU
integrations, GBK execution and physical-router execution retain their agreed
exclusions or deferrals; core contracts keep their separate owners.

## Final transition and artifact lifecycle

The [transition receipt](baseline_handoff_transition.json) preserves the exact
before/after bytes of both status-only lock changes and the documentation hashes.
Source commits and historical locks do not change. The
[final verification receipt](final_baseline_verification.json) binds this handoff
to fresh source identity and the affected pin/path/document checks.

All new decision and handoff files stay outside the frozen dated evidence
prefix. No build outputs are produced for this documentation/status handoff.
Previously completed installed consumers reclaimed 1,737,369,065 temporary bytes;
final evidence staging/restoration reclaimed 9,301,131,719 bytes. Stable preset
builds, immutable evidence, source fixtures, databases and shared caches remain.
No commit, push, tag or publication is implied by this completion.
