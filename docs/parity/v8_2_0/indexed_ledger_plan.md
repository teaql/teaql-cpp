# Generated identities in metadata and ledgers

Continue M4 S3 from the sparse mutation-value checkpoint: 477 production and
1,108 acceptance inputs. Keep the complete M0–M7 objective and the approved
recovery/Fix exceptions. Generation remains a later runtime consumer.

## Required contracts

1. Typed entities optionally expose immortal `EntitySymbols`. `EntityKey` carries
   that owner while preserving canonical entity/ID equality and ordering. Copies
   retain the owner, and raw Debug renders the actual optional binding.
2. `EntityDescriptor` can admit a validated dictionary for its canonical name.
   Registry slots are scoped by model identity and entity ordinal. Preserve
   checked named fallbacks, replacement/unbinding behavior, exact error ordering
   and independent custom MetadataStore implementations. Destination copies
   rebuild index references inside their own Context; no index extends a User.
3. Change sets bind typed keys once, retain extras, and support checked direct
   slot reads/writes. Invalid entity/owner/slot input rejects before ledger edits.
   Clearing, copying, frame rollback and composition preserve bindings. Equal
   names do not authorize mixing generating layouts; conflict validation occurs
   before importing fields or lifecycle intentions.
4. Keep `EntityValues` distinct while delegating storage to `MutationValues`.
   Graph conversion, canonical-to-storage aliases and selected mutation plans
   retain indexed storage without creating independently writable maps. Existing
   `.fields` usage remains an explicit named compatibility boundary.
5. Context symbol/key lookup and ledger preflight reject a foreign model before
   Policy/provider writes. Inspect assignments, dynamic keys, new/delete/recover
   intentions independently; preserve the locked source's admission boundaries.
   Canonical relation names remain distinct from native storage properties and
   quoted SQL column names.

Shared immutable descriptor contents and their complete new Debug structure are
M4 S4. Finalized borrowed Policy/privacy/Checker consumers are M4 S5. Do not claim
either from this stage, or change their ownership model through an implicit
shared pointer. Registry name/slot lookup may reuse one immutable descriptor
address in C++; that storage choice does not change dictionary ownership.

## Acceptance and source discipline

Execute the unchanged locked Rust runtime's generated-symbol tests and shared
public operation sequences against actual core/runtime crates, not a substitute
Value implementation. Cover typed versus named key equality, duplicate-text
layouts, all admission precedence, NULL versus absent fields, frame rollback,
named-first binding, composition atomicity, model registration/replacement,
cross-Context copies and actual User deletion. Qualify Context factory/default
trait and private implementation inheritance at real C++ call sites. Measure
warmed lookup/update allocation behavior separately from correctness.

Run relevant native integration, module/mixed consumers for changed exports and
ASan/UBSan for ownership and asynchronous boundaries, with leak scanning off.
Retain 2,208 named-state Debug, 53 subtype and 108 governed graph observations
under existing exceptions. Preserve historical corpora/receipts and their unique
fixture owners; new current checks do not consume historical evidence.

Capture parent preimages before edits. Keep reference/candidate code and outputs
separate. All Python acceptance decisions must remain unconditional under normal
and optimized execution, including imported corruption controls. Format C++ with
both pinned commands and verify active paths/exports independently of semantics.
Freeze and replay the complete source transition before closing the checkpoint.
Reuse supported profile directories; retain compact diagnostics and remove only
verified task-owned disposable outputs after children exit.
