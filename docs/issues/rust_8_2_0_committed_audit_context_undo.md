## Summary

In a prepared inherited graph Save, a failing application audit sink returns the correct `RuntimeError::AuditAfterCommit` **after the database transaction commits**, but the saved graph's pending ledger is repopulated with already committed automatic Context fields from the new child.

The commit path clears the ledger correctly. The outer `ContextUndo` guard remains armed because an `await?` propagates `AuditAfterCommit` before `context_undo.accept()`. Its destructor then restores the captured `created_by` and `stamp` into the just-cleared ledger. The result incorrectly looks like unsaved child intent, despite the confirmed commit.

This is a runtime state-consistency bug. The reproduced database contents are committed and correct; no database corruption or successful retry is claimed.

## Executed versions and scope

- Rust runtime: **8.2.0**, [`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`](https://github.com/teaql/teaql-rs/commit/ebbc6c3ef3f241e4f35f4db997944fe31853cc51).
- Generator: **4.3.0**, [`2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7`](https://github.com/teaql/teaql-code-gen/commit/2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7); Rust `rust-lib-core` output.
- Linux `x86_64-unknown-linux-gnu`; `rustc 1.97.1 (8bab26f4f 2026-07-14)`, Cargo `1.97.1 (c980f4866 2026-06-30)`, LLVM 22.1.6.
- In-memory SQLite through the generated data-service/provider wiring.
- The generated Rust SDK was not patched. Reference revisions and generated SDK source hashes were checked before and after execution.

This report concerns the executed **8.2.0** reference. It has **not** been rerun against 8.3.0 or current `main`.

## Exact trigger and public API path

The attached model has `Document -> RegionalDocument -> PriorityDocument`, `Entry -> PriorityEntry`, a Tenant Context root, and managed Context fields `created_by` / `stamp`.

1. Create the generated SQLite service runtime and ensure its schema. Seed a complete persisted root (ID 11), an existing child (21) and a child to delete (22), all at version 1.
2. Register the generated typed Checkers, an `actorName` Context Fix resolver, an allowing Mutation Policy and a `SafeAuditEventSink` that records each event and returns `RuntimeError::Event("Application audit delivery failed")`.
3. Load complete concrete root/child entities. Create a new PriorityEntry (ID 101 with `AtomicCounterIdGenerator::new(100)`), set its business fields and `stamp="initial"`, and **explicitly invoke** `PriorityEntryChecker::fix_typed(..., CheckObjectStatus::Create, ...)` before composition. Preparation succeeds, adds `created_by="CREATED"`, and performs no SQL or Save.
4. Modify the parent, modify child 21, mark child 22 for deletion, and join all child pending intent with `include_pending_mutations_from`.
5. Retain `let ledger = parent.entity_runtime_state()` and call `parent.audit_as("Save the generated inherited graph").save(&user_context)`.
6. Inspect `ledger.current_change_set()` after the returned committed error, and query the database independently.

The **explicit preparation** step matters: the locked pending-only joined Save path does not automatically call the child typed Checker. The observed defect is on this prepared path; it is not a claim that every graph Save has this residue.

## Actual result

Both selected cases (`en/audit` and `fr/audit`) return the same typed committed error:

```json
{
  "error": {
    "cause": {
      "cause": null,
      "findings": [],
      "human": "entity event error: Application audit delivery failed",
      "kind": "Event"
    },
    "findings": [],
    "human": "AUDIT_DELIVERY_AFTER_COMMIT: transaction committed but audit delivery failed; do not retry the mutation blindly",
    "kind": "AuditAfterCommit"
  },
  "id": null,
  "json": null,
  "ok": false,
  "version": null
}
```

All four committed entity audit deliveries are attempted. SQLite is back in autocommit mode. Nevertheless the retained graph ledger contains this already committed new-child change:

```json
{
  "changes": [
    {
      "entity": "PriorityEntry",
      "id": 101,
      "originalVersion": null,
      "values": {
        "created_by": "CREATED",
        "stamp": "initial"
      }
    }
  ],
  "empty": false,
  "present": true
}
```

It is the **new PriorityEntry child**, not the graph root. The newly recreated entry has no original version.

The committed physical rows confirm that the create/update/delete succeeded:

| Row | Committed result |
| --- | --- |
| Document 11 | `name="changed"`, `stamp="UPDATED"`, version 2 |
| RegionalDocument 11 / PriorityDocument 11 | `region="south"`, `code="EDIT"` |
| Entry 21 / PriorityEntry 21 | `note="updated"`, quantity 4, `code="EDIT"`, version 2 |
| Entry 22 | Soft-deleted, version -2 |
| Entry 101 / PriorityEntry 101 | `created_by="CREATED"`, `stamp="initial"`, `note="added"`, quantity 3, `code="NEW"`, version 1 |

## Expected result

Once this transaction is confirmed committed, the committed mutations must stay cleared from pending intent even if subsequent audit delivery fails. For this fully saved fixture, the expected ledger is:

```json
{"present":true,"empty":true,"changes":[]}
```

Keep the existing `AuditAfterCommit` classification/message and the attempt to deliver all four audit events. Preserve automatic-field undo for genuine **pre-commit** failures such as Checker/Policy rejection and provider rollback. Do not clear unrelated pending work merely to suppress the symptom.

## Source analysis at the locked runtime commit

The control flow explains the exact residual fields:

1. The outer Save arms [`ContextUndo::capture`](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-runtime/src/entity_save.rs#L2828) before preflight. [`capture`](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-runtime/src/entity_save/context_undo.rs#L12-L57) stores the prior managed/custom Context field values for the participating entity keys, including the explicitly prepared child values.
2. The inner [`save_ledger_dyn` success path](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-runtime/src/entity_save.rs#L397-L414) commits the provider transaction, calls `root.clear_committed()`, then calls `commit_audit::deliver(context, audit_events)?`.
3. [`commit_audit::deliver`](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-runtime/src/commit_audit.rs#L126-L144) attempts every event, then returns `RuntimeError::AuditAfterCommit` if a sink failed.
4. The outer [`saver.save_ledger_dyn(...).await?`](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-runtime/src/entity_save.rs#L2842-L2843) returns early. The following `context_undo.accept()` is never reached.
5. [`ContextUndo::drop`](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-runtime/src/entity_save/context_undo.rs#L58-L74) is therefore still armed. For captured `Some` values it calls `root.set(...)`, reintroducing `created_by="CREATED"` and `stamp="initial"` after the successful commit cleared them.

The issue is **not** that `root.clear_committed()` is absent. A post-commit error is being treated like an unsuccessful transactional attempt by the automatic-field undo guard. Please distinguish a confirmed committed outcome before propagating `AuditAfterCommit`, so that guard cannot recreate committed intent. Any change should preserve the pre-commit undo behavior.

## Regression scope and checks

The prepared corpus contains 28 complete observations: 26 agree with the independent C++ execution, and these two language variants differ only in the post-commit pending state. Rows, SQL, errors, Policy/Fix evidence and audit payloads otherwise agree. The separate unprepared corpus agrees on all 28 observations and is not substituted for this prepared reproduction.

Suggested regression coverage:

- Use generated inherited root/child entities, explicitly prepare the new child's Context fields, join pending mutations, and make the audit sink fail.
- Assert the provider actually commits, the expected rows/versions are persisted, and all four events are attempted.
- Assert `AuditAfterCommit` is returned while the committed graph ledger remains empty.
- Cover at least the new child's managed fields and both language variants.
- Retain rejection/rollback tests to prove pre-commit undo restores only its intended automatic fields and preserves business edits and unrelated entity identities.

Related: #271 concerns an ordinary hydration error returned after commit. This case already returns the correct **typed** `AuditAfterCommit`; the distinct defect is `ContextUndo` recreating pending child changes after the confirmed commit.

## Reproduction material

The model and observer below are the exact sources used in the executed run. The small `cases.json` selects the affected input(s) from that run's larger corpus. This report packages existing executed evidence; the reduced standalone Cargo layout below has not been separately rebuilt.

1. Check out `teaql/teaql-rs` at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51` as `repro/teaql-rs`.
2. With Generator 4.3.0 at the commit above, generate the Rust `rust-lib-core` SDK for the following model. Put its generated `lib/` directory at `repro/generated/lib/`; keep the SDK source unchanged.
3. Save the manifest as `repro/Cargo.toml`, the observer as `repro/src/main.rs`, and the selected input as `repro/cases.json`.
4. Run from `repro/`:

```bash
TEAQL_GENERATED_INHERITED_GRAPH_CASES="$PWD/cases.json" cargo run --manifest-path Cargo.toml
```

The standalone manifest explicitly declares the observer's direct imports and patches all six TeaQL crates to the same local 8.2.0 source, so the domain SDK and observer share one runtime.

<details>
<summary>Exact model</summary>

```xml
<root name="cpp_inherited_graph_8_2_0" teaql_rs_version="8.2.0"
      teaql_rs_generated_symbols="true" json_field_naming="PascalCase"
      org="teaql" data_service="sqlite">
    <tenant _message_label_en="Workspace" _message_label_fr="Espace" name="string()" />
    <document _message_label_en="Document" _message_label_fr="Document"
              _audit_mask_fields="name" tenant="tenant(contextRoot=true)"
              name="string(min=2 max=24 message_label_en=Title message_label_fr=Titre)"
              created_by="string(createFunction=actorName createFunctionArgNames=prefix prefix=CREATED)"
              stamp="string(updateFunction=actorName updateFunctionArgNames=prefix prefix=UPDATED)" />
    <regional_document _parent="document" region="string(min=2 max=8 message_label_en=Region message_label_fr=Région)" />
    <priority_document _parent="regional_document"
                       _message_label_en="Priority document" _message_label_fr="Document prioritaire"
                       code="string(min=3 max=12 message_label_en=Code message_label_fr=Code)" />
    <entry _message_label_en="Line item" _message_label_fr="Ligne" document="document()"
           note="string(min=2 max=24 message_label_en=Memo message_label_fr=Remarque)"
           quantity="integer(min=1 max=10 message_label_en=Quantity message_label_fr=Quantité)"
           created_by="string(createFunction=actorName createFunctionArgNames=prefix prefix=CREATED)"
           stamp="string(updateFunction=actorName updateFunctionArgNames=prefix prefix=UPDATED)" />
    <priority_entry _parent="entry" _message_label_en="Priority item" _message_label_fr="Ligne prioritaire"
                    code="string(min=3 max=12 message_label_en=Code message_label_fr=Code)" />
</root>
```

Model SHA-256: `96c6befa3261563b2cb2c4e24c239a7cad2c7148f7b7800752778c963ec8e2d3`.

</details>

<details>
<summary>Standalone Cargo.toml</summary>

```toml
[package]
name="teaql-issue-repro"
version="0.0.0"
edition="2024"
[workspace]
[dependencies]
domain={package="cpp-inherited-graph-8-2-0-core",path="generated/lib"}
teaql-core={path="teaql-rs/teaql-core"}
serde_json="1"
teaql-runtime={path="teaql-rs/teaql-runtime"}
[patch.crates-io]
teaql-core={path="teaql-rs/teaql-core"}
teaql-macros={path="teaql-rs/teaql-macros"}
teaql-runtime={path="teaql-rs/teaql-runtime"}
teaql-data-service={path="teaql-rs/teaql-data-service"}
teaql-sql={path="teaql-rs/teaql-sql"}
teaql-provider-sqlite={path="teaql-rs/teaql-provider-sqlite"}
```

</details>

<details>
<summary>Selected cases.json</summary>

```json
{
  "cases": [
    {
      "id": "en/audit",
      "language": "en",
      "mode": "audit"
    },
    {
      "id": "fr/audit",
      "language": "fr",
      "mode": "audit"
    }
  ]
}
```

</details>

<details>
<summary>Complete unchanged executed Rust observer (395 lines)</summary>

```rust
//! Generated joined inheritance, configured reads, governance and graph Save.
extern crate teaql_runtime;
use teaql_core::eval_location::NotLoadedDiagnostic;
use domain::{AuditedSave as _, Document, DocumentChecker, DocumentCheckerLogic,
    Entry, EntryChecker, EntryCheckerLogic, PriorityDocument, PriorityDocumentChecker,
    PriorityDocumentCheckerLogic, PriorityEntry, PriorityEntryChecker, PriorityEntryCheckerLogic, E, Q};
use serde_json::{json, Value as Json};
use std::{future::Future, sync::{Arc, Mutex}, task::{Context, Poll, Waker}};
use teaql_core::{Entity, IdentifiableEntity, Value, VersionedEntity};
use teaql_runtime::{AtomicCounterIdGenerator, CheckObjectStatus, CheckResult, CheckResults,
    ContextFixError, ContextFixInput, ContextFixResolver,
    JsonFieldNamingProfile, LedgerEntity, MutationDecision, MutationPlan, MutationPolicy,
    MutationPolicyIdentity, ObjectLocation, RuntimeError, SafeAuditEvent, SafeAuditEventSink,
    TypedEntityChecker, TypedChecker, UserContext};

#[derive(Default)]
struct State {
    checks: Vec<String>,
    resolutions: Vec<String>,
    plans: Vec<Json>,
    execution_ids: Vec<String>,
    audits: Vec<Json>,
}
type Shared = Arc<Mutex<State>>;

fn ready<F: Future>(future: F) -> F::Output {
    let mut future = std::pin::pin!(future);
    match future.as_mut().poll(&mut Context::from_waker(Waker::noop())) {
        Poll::Ready(value) => value,
        Poll::Pending => panic!("The local SQLite graph fixture must complete synchronously"),
    }
}

#[derive(Clone)]
struct Logic { state: Shared, mode: String }
impl DocumentCheckerLogic for Logic {
    fn fix_document(&self, _: &UserContext, entity: &mut Document, status: CheckObjectStatus,
        _: &ObjectLocation, _: &mut CheckResults) {
        self.state.lock().unwrap().checks.push(format!("fix:Document:{}:{}:{}",
            entity.id(), status.as_str(), entity.name()));
    }
    fn check_document(&self, _: &UserContext, entity: &Document, status: CheckObjectStatus,
        _: &ObjectLocation, _: &mut CheckResults) {
        self.state.lock().unwrap().checks.push(format!("check:Document:{}:{}:{}",
            entity.id(), status.as_str(), entity.name()));
    }
}
impl EntryCheckerLogic for Logic {
    fn fix_entry(&self, _: &UserContext, entity: &mut Entry, status: CheckObjectStatus,
        _: &ObjectLocation, _: &mut CheckResults) {
        self.state.lock().unwrap().checks.push(format!("fix:Entry:{}:{}:{}:{}",
            entity.id(), status.as_str(), entity.note(), entity.quantity()));
        if self.mode == "repair" && entity.note() == "repair" { entity.update_note("fixed"); }
    }
    fn check_entry(&self, _: &UserContext, entity: &Entry, status: CheckObjectStatus,
        location: &ObjectLocation, results: &mut CheckResults) {
        self.state.lock().unwrap().checks.push(format!("check:Entry:{}:{}:{}:{}",
            entity.id(), status.as_str(), entity.note(), entity.quantity()));
        if self.mode == "checker" && entity.id() == 21 {
            results.push(CheckResult::required(location.clone().member("note"))
                .with_message("The entry requires application approval"));
        }
    }
}

impl PriorityDocumentCheckerLogic for Logic {
    fn fix_priority_document(&self, _: &UserContext, entity: &mut PriorityDocument,
        status: CheckObjectStatus, _: &ObjectLocation, _: &mut CheckResults) {
        self.state.lock().unwrap().checks.push(format!("fix:PriorityDocument:{}:{}:{}:{}:{}",
            entity.id(),status.as_str(),entity.name(),entity.region(),entity.code()));
    }
    fn check_priority_document(&self, _: &UserContext, entity: &PriorityDocument,
        status: CheckObjectStatus, _: &ObjectLocation, _: &mut CheckResults) {
        self.state.lock().unwrap().checks.push(format!("check:PriorityDocument:{}:{}:{}:{}:{}",
            entity.id(),status.as_str(),entity.name(),entity.region(),entity.code()));
    }
}
impl PriorityEntryCheckerLogic for Logic {
    fn fix_priority_entry(&self, _: &UserContext, entity: &mut PriorityEntry,
        status: CheckObjectStatus, _: &ObjectLocation, _: &mut CheckResults) {
        self.state.lock().unwrap().checks.push(format!("fix:PriorityEntry:{}:{}:{}:{}:{}",
            entity.id(),status.as_str(),entity.note(),entity.quantity(),entity.code()));
        if self.mode == "repair" && entity.note() == "repair" { entity.update_note("fixed"); }
    }
    fn check_priority_entry(&self, _: &UserContext, entity: &PriorityEntry,
        status: CheckObjectStatus, location: &ObjectLocation, results: &mut CheckResults) {
        self.state.lock().unwrap().checks.push(format!("check:PriorityEntry:{}:{}:{}:{}:{}",
            entity.id(),status.as_str(),entity.note(),entity.quantity(),entity.code()));
        if self.mode == "checker" && entity.id() == 21 {
            results.push(CheckResult::required(location.clone().member("note"))
                .with_message("The entry requires application approval"));
        }
    }
}

struct Resolver(Shared);
impl ContextFixResolver for Resolver {
    fn resolve(&self, _: &UserContext, input: &ContextFixInput<'_>) -> Result<Value, ContextFixError> {
        self.0.lock().unwrap().resolutions.push(format!("{}:{}:{}:{}:{}", input.entity,
            input.field, input.function, input.status.as_str(), input.arguments.join("|")));
        if input.function != "actorName" { return Err(ContextFixError); }
        Ok(Value::Text(input.arguments.first().cloned().unwrap_or_default()))
    }
}

struct Policy { state: Shared, deny: bool }
impl MutationPolicy for Policy {
    fn identity(&self) -> MutationPolicyIdentity {
        MutationPolicyIdentity::new("graph-save", "1", "graph-save-fixture-v1")
    }
    fn review(&self, _: &UserContext, plan: &MutationPlan) -> MutationDecision {
        let operations: Vec<_> = plan.operations.iter().map(|op| {
            let changed: std::collections::BTreeMap<_, _> = op.changed_values.iter()
                .map(|(key, value)| (key.to_owned(), value.to_json_value())).collect();
            json!({"kind": format!("{:?}", op.kind), "entity": op.entity.entity,
                "id": op.entity.id.to_json_value(), "version": op.original_version, "values": changed})
        }).collect();
        let mut state = self.state.lock().unwrap();
        state.execution_ids.push(plan.execution_id.clone());
        state.plans.push(json!({"root": plan.root_entity_type, "request": plan.request_key,
            "reason": plan.audit_reason, "executionPresent": !plan.execution_id.is_empty(),
            "operations": operations}));
        if self.deny { MutationDecision::deny("GRAPH_DENIED", "Application denied this graph", ["entry_list"]) }
        else { MutationDecision::allow() }
    }
}

fn rows(executor: &domain::DataServiceMutationExecutor) -> Json {
    let connection = executor.connection();
    let connection = connection.lock().unwrap();
    let mut result = serde_json::Map::new();
    for (name, table, order) in [("tenant", "tenant_data", "id"),
        ("document", "document_data", "id"), ("regionalDocument", "regional_document_data", "id"),
        ("priorityDocument", "priority_document_data", "id"), ("entry", "entry_data", "id"),
        ("priorityEntry", "priority_entry_data", "id")] {
        let present: bool = connection.query_row(
            "SELECT EXISTS(SELECT 1 FROM sqlite_master WHERE type='table' AND name=?)",
            [table], |row| row.get(0)).unwrap();
        let mut values = Vec::new();
        if present {
            let mut statement = connection.prepare(&format!("SELECT * FROM {table} ORDER BY {order}")).unwrap();
            let columns: Vec<_> = statement.column_names().into_iter().map(str::to_owned).collect();
            let mut cursor = statement.query([]).unwrap();
            while let Some(row) = cursor.next().unwrap() {
                let mut value = serde_json::Map::new();
                for (index, column) in columns.iter().enumerate() {
                    let cell = if matches!(column.as_str(),
                        "id" | "tenant" | "document" | "version" | "quantity") {
                        json!(row.get::<_,Option<i64>>(index).unwrap())
                    } else {
                        json!(row.get::<_,Option<String>>(index).unwrap())
                    };
                    value.insert(column.clone(), cell);
                }
                values.push(Json::Object(value));
            }
        }
        result.insert(name.into(), json!({"present":present,"rows":values}));
    }
    result.insert("autocommit".into(), json!(connection.is_autocommit()));
    Json::Object(result)
}

struct Sink { state: Shared, executor: domain::DataServiceMutationExecutor, fail: bool }
impl SafeAuditEventSink for Sink {
    fn on_safe_event(&self, _: &UserContext, event: &SafeAuditEvent) -> Result<(), RuntimeError> {
        let mut state = self.state.lock().unwrap();
        let fields: Vec<_> = event.fields.iter().map(|field| json!({"name": field.name,
            "value": field.value, "masked": field.masked, "truncated": field.truncated,
            "rawLength": field.raw_length, "outputLength": field.output_length,
            "maskReason": field.mask_reason, "truncateReason": field.truncate_reason})).collect();
        let trace: Vec<_> = event.trace_chain.iter().map(|frame| json!({"kind": format!("{:?}", frame.kind),
            "entity": frame.entity_type, "id": frame.entity_id, "comment": frame.comment})).collect();
        let governance = event.mutation_governance.as_ref().map(|value| {
            let operations: Vec<_> = value.operations.iter().map(|op| json!({"kind": format!("{:?}", op.kind),
                "entity": op.entity.entity, "id": op.entity.id.to_json_value(), "fields": op.changed_fields})).collect();
            json!({"executionMatchesPolicy": state.execution_ids.iter().any(|id| id == &value.execution_id),
                "request": value.request_key, "source": format!("{:?}", value.source),
                "approval": format!("{:?}", value.approval_status), "warnings": value.warning_codes,
                "policy": value.policy.as_ref().map(|p| json!({"id": p.id, "version": p.version,
                    "fingerprint": p.fingerprint})), "operations": operations})
        });
        state.audits.push(json!({"kind": format!("{:?}", event.kind), "entity": event.entity,
            "id": event.entity_id, "fields": fields, "trace": trace, "governance": governance,
            "bootstrapAbsent": event.bootstrap_audit.is_none(), "stored": rows(&self.executor)}));
        if self.fail { Err(RuntimeError::Event("Application audit delivery failed".into())) } else { Ok(()) }
    }
}

fn error(value: &RuntimeError) -> Json {
    let mut findings = Vec::new();
    let mut cause = Json::Null;
    let kind = match value {
        RuntimeError::Check(values) => {
            findings = values.iter().map(|finding| finding.to_wire(JsonFieldNamingProfile::CamelCase)).collect();
            "Check"
        },
        RuntimeError::Policy(_) => "Policy", RuntimeError::Graph(_) => "Graph",
        RuntimeError::Behavior(_) => "Behavior", RuntimeError::Event(_) => "Event",
        RuntimeError::OptimisticLockConflict { .. } => "OptimisticLockConflict",
        RuntimeError::AuditAfterCommit { source } => { cause = error(source); "AuditAfterCommit" },
        RuntimeError::Transaction(_) => "Transaction", _ => panic!("Unexpected error: {value:?}"),
    };
    json!({"kind": kind, "human": value.to_string(), "findings": findings, "cause": cause})
}

fn pending(ledger: Option<&teaql_runtime::EntityRuntimeState>) -> Json {
    let Some(ledger) = ledger else { return json!({"present":false,"empty":true,"changes":[]}); };
    let changes = ledger.current_change_set();
    let rows: Vec<_> = changes.changes().iter().map(|(key, values)| {
        let values: std::collections::BTreeMap<_,_> = values.iter()
            .map(|(name,value)|(name.to_owned(),value.to_json_value())).collect();
        json!({"entity":key.entity,"id":key.id.to_json_value(),
            "originalVersion":ledger.get_original_version(key),"values":values})
    }).collect();
    json!({"present":true,"empty":changes.is_empty(),"changes":rows})
}
fn encoded<T: Entity>(user_context: &domain::ServiceRuntime, entity: &T) -> Json {
    match user_context.encode_entity_json(entity, domain::generated_json_field_naming_profile()) {
        Ok(text) => json!({"ok": true, "text": text, "value": serde_json::from_str::<Json>(&text).unwrap(),
            "wire": Json::Null, "human": Json::Null}),
        Err(error) => json!({"ok": false, "text": Json::Null, "value": Json::Null,
            "wire": error.to_wire(), "human": error.to_string()}),
    }
}
fn failed(error: NotLoadedDiagnostic) -> Json {
    json!({"ok": false, "value": Json::Null, "wire": error.to_wire(), "human": error.to_string()})
}
fn good(value: Json) -> Json {
    json!({"ok": true, "value": value, "wire": Json::Null, "human": Json::Null})
}
fn read_view(user_context: &UserContext, sql: &Arc<Mutex<Vec<String>>>, id: u64) -> Json {
    sql.lock().unwrap().clear();
    let entity = ready(Q::priority_documents().with_id_is(id)
        .comment("Read the complete inherited graph").purpose("Verify configured Q E and JSON")
        .execute_for_one(user_context)).unwrap();
    let Some(entity) = entity else { return Json::Null; };
    let owner = ready(Q::documents().with_id_is(id).select_entry_list()
        .comment("Read the declaring collection owner").purpose("Verify inherited collection views")
        .execute_for_one(user_context)).unwrap().unwrap();
    let before = sql.lock().unwrap().len();
    let name = match E::priority_document(&entity).get_name().try_eval() {
        Ok(v) => good(json!(v)),Err(e) => failed(e),
    };
    let region = match E::priority_document(&entity).get_region().try_eval() {
        Ok(v) => good(json!(v)),Err(e) => failed(e),
    };
    let code = match E::priority_document(&entity).get_code().try_eval() {
        Ok(v) => good(json!(v)),Err(e) => failed(e),
    };
    let count = match E::document(&owner).get_entry_list().size().try_eval() {
        Ok(v) => good(json!(v)),Err(e) => failed(e),
    };
    let note = match E::document(&owner).get_entry_list().first().get_note().try_eval() {
        Ok(v) => good(json!(v)),Err(e) => failed(e),
    };
    let model_json = encoded(user_context,&entity);
    let owner_json = encoded(user_context,&owner);
    let after = sql.lock().unwrap().len();
    json!({"name":name,"region":region,"code":code,"count":count,"firstNote":note,
        "json":model_json,"ownerJson":owner_json,"eStatements":after-before,"sql":sql.lock().unwrap().clone()})
}

fn outcome<T: Entity + IdentifiableEntity + VersionedEntity>(user_context: &UserContext, result: &Result<T,RuntimeError>) -> Json {
    match result {
        Ok(value) => json!({"ok":true,"id":value.id_value().to_json_value(),"version":value.version(),
            "json":encoded(user_context,value),"error":Json::Null}),
        Err(value) => json!({"ok":false,"id":Json::Null,"version":Json::Null,
            "json":Json::Null,"error":error(value)}),
    }
}

fn observe(case: &Json) -> Json {
    let mode = case["mode"].as_str().unwrap();
    let mut user_context = ready(domain::service_runtime(domain::ServiceRuntimeConfig {
        database_url: ":memory:".into(),
    })).unwrap();
    ready(user_context.ensure_schema()).unwrap();
    user_context.set_locale_code(case["language"].as_str().unwrap()).unwrap();
    user_context.set_internal_id_generator(AtomicCounterIdGenerator::new(100));
    let executor = user_context.require_resource::<domain::DataServiceMutationExecutor>().unwrap().clone();
    if mode != "create" {
        executor.connection().lock().unwrap().execute_batch(
            "INSERT INTO document_data(id,tenant,name,created_by,stamp,version) VALUES(11,1,'original','seed','old',1);\
             INSERT INTO regional_document_data(id,region) VALUES(11,'north');\
             INSERT INTO priority_document_data(id,code) VALUES(11,'ROOT');\
             INSERT INTO entry_data(id,document,note,quantity,created_by,stamp,version) VALUES\
             (21,11,'existing',1,'seed','old',1),(22,11,'removable',2,'seed','old',1);\
             INSERT INTO priority_entry_data(id,code) VALUES(21,'OLD'),(22,'DEL');").unwrap();
    }
    let sql = Arc::new(Mutex::new(Vec::<String>::new()));
    let capture = sql.clone();
    let query_executor = user_context.require_resource::<domain::DataServiceExecutor>().unwrap().clone()
        .with_query_metadata_observer(Arc::new(move |metadata| {
            capture.lock().unwrap().push(metadata.parameterized_query.clone().unwrap());
        }));
    user_context.insert_resource(query_executor);
    let state = Arc::new(Mutex::new(State::default()));
    let logic = Logic { state:state.clone(),mode:mode.into() };
    let mut registry = domain::checker_registry();
    registry.register(TypedEntityChecker::<Document,_>::new(DocumentChecker::new(logic.clone())));
    registry.register(TypedEntityChecker::<Entry,_>::new(EntryChecker::new(logic.clone())));
    registry.register(TypedEntityChecker::<PriorityDocument,_>::new(PriorityDocumentChecker::new(logic.clone())));
    registry.register(TypedEntityChecker::<PriorityEntry,_>::new(PriorityEntryChecker::new(logic.clone())));
    user_context.set_checker_registry(registry);
    user_context = user_context.with_context_fix_resolver(Resolver(state.clone()));
    let policy: Arc<dyn MutationPolicy> = Arc::new(Policy { state:state.clone(),deny:mode=="deny" });
    user_context.set_mutation_policy_registry(move |_: &str| Some(policy.clone()));
    user_context.set_custom_event_sink(Sink { state:state.clone(),executor:executor.clone(),fail:mode=="audit" });
    let before_rows = rows(&executor);
    let before_view = if mode == "create" { Json::Null } else { read_view(&user_context,&sql,11) };
    let mut parent = if mode == "create" {
        let mut value = Q::priority_documents().comment("Create an inherited graph root")
            .purpose("Qualify joined graph persistence and governance").new_entity(&user_context);
        value.update_name("new root").update_region("north").update_code("ROOT").update_stamp("initial");
        value
    } else {
        ready(Q::priority_documents().with_id_is(11).comment("Load the concrete inherited root")
            .purpose("Preserve authoritative joined versions").execute_for_one(&user_context)).unwrap().unwrap()
    };
    let root_id = parent.id();
    let mut existing = if mode == "create" { None } else {
        Some(ready(Q::priority_entries().with_id_is(21).comment("Load the concrete child to update")
            .purpose("Preserve its authoritative version for graph Save").execute_for_one(&user_context)).unwrap().unwrap())
    };
    let mut removable = if mode == "create" { None } else {
        Some(ready(Q::priority_entries().with_id_is(22).comment("Load the concrete child to delete")
            .purpose("Preserve its authoritative version for graph Save").execute_for_one(&user_context)).unwrap().unwrap())
    };
    let mut added = Q::priority_entries().comment("Create an inherited graph child")
        .purpose("Qualify create update and delete in one Save").new_entity(&user_context);
    added.update_document_id(root_id).update_note("added").update_quantity(3).update_code("NEW").update_stamp("initial");
    let mut preparation=Json::Null;
    if !matches!(mode,"noop"|"root"|"delete"|"family") {
        let mut findings=CheckResults::new();
        PriorityEntryChecker::new(logic).fix_typed(&user_context,&mut added,
            CheckObjectStatus::Create,&ObjectLocation::root(),&mut findings);
        if !findings.is_empty() { panic!("Trusted new participant preparation must succeed"); }
        let ledger=added.entity_runtime_state();
        preparation=json!({"entity":"PriorityEntry","pending":pending(ledger.as_ref()),
            "findings":findings.iter().map(|finding|finding.to_wire(JsonFieldNamingProfile::CamelCase)).collect::<Vec<_>>(),
            "evidence":user_context.last_fix_evidence().iter().map(|item|json!({
                "entity":item.entity_type,"path":item.model_path,"source":format!("{:?}",item.source),
                "label":item.source_label})).collect::<Vec<_>>()});
    }
    let mixed = !matches!(mode,"noop"|"root"|"delete"|"create"|"family");
    if mixed || mode == "root" { parent.update_name("changed").update_region("south").update_code("EDIT"); }
    if mixed {
        let child = existing.as_mut().unwrap();
        child.update_note(if mode=="repair" { "repair" } else { "updated" })
            .update_quantity(if mode=="bound" { 0 } else { 4 })
            .update_code(if mode=="code_bound" { "X" } else { "EDIT" });
        removable.as_mut().unwrap().mark_for_deletion();
        parent.include_pending_mutations_from(child).unwrap();
        parent.include_pending_mutations_from(removable.as_ref().unwrap()).unwrap();
        parent.include_pending_mutations_from(&added).unwrap();
    } else if mode == "delete" {
        removable.as_mut().unwrap().mark_for_deletion();
        parent.include_pending_mutations_from(removable.as_ref().unwrap()).unwrap();
    } else if mode == "create" { parent.include_pending_mutations_from(&added).unwrap(); }
    else if mode == "noop" { parent.include_pending_mutations_from(existing.as_ref().unwrap()).unwrap(); }
    if mode == "stale" { executor.connection().lock().unwrap().execute_batch("UPDATE entry_data SET version=2 WHERE id=21").unwrap(); }
    if mode == "provider" { executor.connection().lock().unwrap().execute_batch(
        "CREATE TRIGGER reject_priority_entry BEFORE INSERT ON priority_entry_data BEGIN SELECT RAISE(ABORT,'probe insert refused'); END;").unwrap(); }
    let (before,after,result) = if mode == "family" {
        let mut family = ready(Q::documents().with_id_is(11).comment("Read an ancestor family view")
            .purpose("Verify the source family-view persistence boundary").execute_for_one(&user_context)).unwrap().unwrap();
        family.update_name("family attempt");
        let ledger=family.entity_runtime_state();
        let before=pending(ledger.as_ref());
        let result=ready(family.audit_as("Save the generated inherited graph").save(&user_context));
        (before,pending(ledger.as_ref()),outcome(&user_context,&result))
    } else {
        let ledger=parent.entity_runtime_state();
        let before=pending(ledger.as_ref());
        let result=ready(parent.audit_as("Save the generated inherited graph").save(&user_context));
        (before,pending(ledger.as_ref()),outcome(&user_context,&result))
    };
    let evidence: Vec<_> = user_context.last_fix_evidence().iter().map(|item| json!({
        "entity":item.entity_type,"path":item.model_path,"source":format!("{:?}",item.source),"label":item.source_label})).collect();
    let after_view=read_view(&user_context,&sql,root_id);
    let stored=rows(&executor);
    let state=state.lock().unwrap();
    json!({"id":case["id"],"before":before,"after":after,"outcome":result,
        "beforeRows":before_rows,"beforeView":before_view,"afterView":after_view,"preparation":preparation,
        "checks":state.checks,"resolutions":state.resolutions,"plans":state.plans,
        "audits":state.audits,"fixEvidence":evidence,"stored":stored})
}

fn main() {
    let input=include_str!(env!("TEAQL_GENERATED_INHERITED_GRAPH_CASES"));
    let corpus:Json=serde_json::from_str(input).unwrap();
    println!("{}",json!({"input":input,"profile":format!("{:?}",domain::generated_json_field_naming_profile()),
        "cases":corpus["cases"].as_array().unwrap().iter().map(observe).collect::<Vec<_>>()}));
}
```

Observer SHA-256: `2ec34c86001d966dbe3fbcb9673c6e277efe246153c45fd87320b51c25f962eb`.

</details>

## Retained evidence identity

The full original observation is retained by the C++ migration project as `m6_generated_inherited_graph_prepared_original_worker.json` (15,091,687 bytes), SHA-256 `902c1ad9136cbab6343d2353e954cf9cf5cdf5183524a0fc9e072c483f972ac4`. The issue includes the exact source/model and observed error/ledger above, rather than requiring access to that large local receipt.
