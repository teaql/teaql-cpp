# Native JSON runtime-type hint correction, 2026-12-04

A complete scalar/inheritance consumer of public C++ 0.2.0 first exposed an
Assist spelling defect, then a runtime defect independent of that repair.
Using the correct `_type_` key and generated native identity still rejected
both the native view itself and its declared direct child. Diagnostics at the
public framework `decode_runtime_subtype` boundary confirmed correctly scoped
literal identities. No generated domain source was read for discovery or edited.

`JsonReadSession::scalar_row` treated all readonly underscore properties as
opaque JSON Values. The native subtype decoder intentionally accepts a String
Value, so even a text `_type_` could never pass. The correction materializes only
this reserved text discriminator as native text. Ordinary readonly extension
properties remain opaque JSON, and the existing capability check stays before
conversion. Missing/NULL hints, unknown/non-text values and incoming private
runtime state retain their rejection/no-hint contracts.

The same final [regression](../../../tests/native_json_type_hint.cpp) is RED
against the published Conan binary and GREEN against this task's source. Its
controls cover self/direct child, opaque extension carrier, disabled dynamic
capability, missing/NULL, unknown/string/non-text alternatives and forbidden
runtime state. The [receipt](../../evidence/2026-12-04-json-type-hint/receipt.json)
keeps the public failure, source commands and unchanged historical checks.

Seven relevant CTests pass: four native executions (generated/handwritten
hydration Context controls, current traversal identity and the new regression)
and three checks of retained historical receipts. This is not seven new native
semantic qualifications. Formatting checks all 2,236 handwritten files with
clang-format 18.1.8. Module-path verification checks structure/source provenance,
not full semantic parity. No new module, sanitizer, MIPS or full baseline claim
is made; the locked reference, historical handoff and seven compatibility
exceptions remain unchanged.

The source branch already contains the separately qualified pagination-plan
correction. This JSON correction is another scoped change after public d0730d1,
not a new runtime package release or an implicit refresh of Rust 8.2.0 parity.
The complete unchanged public scalar consumer remains failed until separately
re-run against an installed, identified source candidate. Its published binary
failure must remain visible after that source qualification.
