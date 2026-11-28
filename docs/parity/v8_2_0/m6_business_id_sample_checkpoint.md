# Business-ID sample checkpoint

The [sample continuation](m6_business_id_sample_plan.md) now matches all 128
retained inputs and 200 generated sample calls against the unchanged locked
Rust 8.2.0 / Generator 4.3.0 SDK. Complete native results include 6,588 SQL
records, 2,128 safe audits, 32 Fix records and 770 source-aware Info records.
No runtime or generator implementation change is needed. M6/M7 remain open.

## Complete execution surface

The corpus preserves plain, Checker, Behavior and combined modules, optional
encoding keys, root removal, three seeds, Tiny/Small scale, repeated rounds and
the actual SQLite write triggers. It keeps the original provider-backed
internal-ID and Business-ID allocators and the fixed business clock. There is
no replacement application Mutation Policy.

Every schema/prepared/round/close snapshot retains Tenant, Receipt and Ticket
tables, internal-ID rows, Business-ID allocation rows and autocommit state.
Reports, skips and returned error text remain exact. All fifteen SQL fields and
both trace vectors are compared, alongside safe field audit/governance and Fix
evidence. Partial commits and allocation state remain visible on failures.

There are 100 successful or skipped-call reports and 100 expected failures:
64 required Receipt-number failures, 32 missing-key failures and four actual
trigger failures. These are observed outcomes, rather than an inference from
the input's fault label. Context close changes none of the 128 final physical
states. Each native operation Context releases all User arena blocks while the
observer's explicitly Global-owned connection remains available for inspection.

## Diagnostic configuration and Info provenance

The initial complete original execution uses default process/time trace IDs.
Its raw observations and exact observer preimage remain retained. A separate
current execution supplies explicit diagnostic Context labels in both
languages: trace `business_sample` and user label `fixture`. This changes only
the prefix of 2,128 audit execution IDs; all execution sequence suffixes,
business, SQL, Info and physical outcomes remain unchanged. Acceptance compares
the complete configured audit IDs without normalization.

All eight generated implementation headers are byte-identical between those
original jobs. Only the compiler configuration, source manifest and marker
metadata differ. Both publications keep their complete sealed manifests; no
generated file is edited.

Complete native Info records retain severity, target, message and actual C++
file/function/line/column coordinates at all six qualified emission sites. The
only comparison spelling adapter changes the actual Rust crate target
`cpp_business_id_variants_8_2_0_core::sample_data` to the actual C++ namespace
target `cpp_business_id_variants_8_2_0::sample_data`. The previously qualified
source-coordinate checker validates every native record. No log or business
record is projected out of the comparison.

## Qualification and resource scope

Ordinary and optimized Python each admit eight positive operations and reject
110 corruptions through direct/imported helpers. Controls cover original
source/artifact/model binding, input/order/completeness, schema and allocation
state, reports, SQL/trace, audits, Fix, Info payloads, actual coordinates, JSON
types and post-close state. Pinned formatting checks 2,202 handwritten C++
files; current module-path and export checks pass. All 497 production owner
hashes retain the previously qualified lookup-runtime state.

The maximum observed User arena peak is 206,854,400 bytes with at most 36,723
issued objects; Global peak is 12,103,680 bytes. These include observation and
retention machinery and are not deployment RSS. The 512 MiB test allowance does
not change production defaults. This component qualifies native execution;
complete current installed/module/profile delivery remains under M6/M7.

Evidence is retained under
`measurements/migration/2026_11_23_rust_8_2_0/` with prefix
`m6_business_id_sample_`. The checkpoint binds both original jobs/publications,
the explicit diagnostic transition, complete native execution, controls, source
predecessors, final checks and owned cleanup. The two original jobs and native
consumer remove 828,231,879 disposable bytes. Stable preset builds and complete
source/result evidence remain retained.

The inherited inventory also binds the remaining 450 extension, 20 update and
60 governed inputs to the unchanged authentic inheritance declarations. Their
historical sources are explicitly adapted. The already recorded current
whole-model compiler refusal applies to admission; none of these 530 inputs,
or the earlier 48 lookup inputs, gains current behavioral acceptance from that
inventory. No historical binding bridge is reused for current execution.

Inherited disposition, complete configuration/source/Assist, pending decisions,
historical SQL routing, portable evidence and final installed/module/M6/M7
delivery retain their existing obligations.
