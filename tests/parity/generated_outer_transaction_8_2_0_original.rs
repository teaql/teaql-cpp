//! Generated outer transactions; graph evidence helpers retained from the baseline observer.
extern crate teaql_runtime;
use domain::{AuditedSave as _, Document, DocumentChecker, DocumentCheckerLogic,
    Entry, EntryChecker, EntryCheckerLogic, Q};
use serde_json::{json, Value as Json};
use std::{future::Future, sync::{Arc, Mutex}, task::{Context, Poll, Waker}};
use teaql_core::{Entity, TeaqlEntity, Value};
use teaql_runtime::{AtomicCounterIdGenerator, CheckObjectStatus, CheckResult, CheckResults,
    ContextFixError, ContextFixInput, ContextFixResolver, InMemoryCheckerRegistry,
    JsonFieldNamingProfile, LedgerEntity, MutationDecision, MutationPlan, MutationPolicy,
    MutationPolicyIdentity, ObjectLocation, RuntimeError, SafeAuditEvent, SafeAuditEventSink,
    TypedEntityChecker, UserContext};

#[derive(Default)]
struct State {
    checks: Vec<String>,
    resolutions: Vec<String>,
    plans: Vec<Json>,
    execution_ids: Vec<String>,
    audits: Vec<Json>,
    inside: Vec<Json>,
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
    let mut documents = connection.prepare(
        "SELECT id,tenant,name,created_by,stamp,version FROM document_data ORDER BY id").unwrap();
    let documents = documents.query_map([], |row| Ok(json!([row.get::<_,i64>(0)?, row.get::<_,i64>(1)?,
        row.get::<_,String>(2)?, row.get::<_,String>(3)?, row.get::<_,String>(4)?, row.get::<_,i64>(5)?])))
        .unwrap().collect::<Result<Vec<_>, _>>().unwrap();
    let mut entries = connection.prepare(
        "SELECT id,document,note,quantity,created_by,stamp,version FROM entry_data ORDER BY id").unwrap();
    let entries = entries.query_map([], |row| Ok(json!([row.get::<_,i64>(0)?, row.get::<_,i64>(1)?,
        row.get::<_,String>(2)?, row.get::<_,i64>(3)?, row.get::<_,String>(4)?, row.get::<_,String>(5)?,
        row.get::<_,i64>(6)?]))).unwrap().collect::<Result<Vec<_>, _>>().unwrap();
    json!({"documents": documents, "entries": entries, "autocommit": connection.is_autocommit()})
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
fn outcome(result: &Result<Document,RuntimeError>) -> Json {
    match result {
        Ok(value) => json!({"ok":true,"id":value.id(),"version":value.version(),"error":Json::Null}),
        Err(value) => json!({"ok":false,"id":Json::Null,"version":Json::Null,"error":error(value)}),
    }
}
async fn transaction_body(scope: &teaql_runtime::TransactionScope<'_,domain::ServiceRuntimeExecutor>,
    parent: Document, ledger: Option<teaql_runtime::EntityRuntimeState>, state: Shared,
    completion: String, same_context: bool) -> Result<Document,RuntimeError> {
    let result = scope.save_audited(parent.audit_as("Save the generated graph operation")).await;
    let snapshot = json!({"contextSame":same_context,"result":outcome(&result),
        "pending":pending(ledger.as_ref()),"auditCount":state.lock().unwrap().audits.len()});
    state.lock().unwrap().inside.push(snapshot);
    if completion=="rollback" && result.is_ok() {
        return Err(RuntimeError::Graph("Application requested outer graph rollback".into()));
    }
    result
}

fn observe(case: &Json) -> Json {
    let mode = case["mode"].as_str().unwrap();
    let mut user_context = ready(domain::service_runtime(domain::ServiceRuntimeConfig {
        database_url: ":memory:".into(),
    })).unwrap();
    ready(user_context.ensure_schema()).unwrap();
    user_context.set_internal_id_generator(AtomicCounterIdGenerator::new(100));
    let executor = user_context.require_resource::<domain::DataServiceMutationExecutor>().unwrap().clone();
    executor.connection().lock().unwrap().execute_batch(
        "INSERT INTO document_data(id,tenant,name,created_by,stamp,version) VALUES(11,1,'original','seed','old',1);\
         INSERT INTO entry_data(id,document,note,quantity,created_by,stamp,version) VALUES\
         (21,11,'existing',1,'seed','old',1),(22,11,'removable',2,'seed','old',1);").unwrap();
    let state = Arc::new(Mutex::new(State::default()));
    let logic = Logic { state: state.clone(), mode: mode.into() };
    let mut registry = InMemoryCheckerRegistry::new();
    registry.register(TypedEntityChecker::<Document,_>::new(DocumentChecker::new(logic.clone())));
    registry.register(TypedEntityChecker::<Entry,_>::new(EntryChecker::new(logic)));
    user_context.set_checker_registry(registry);
    user_context = user_context.with_context_fix_resolver(Resolver(state.clone()));
    let policy: Arc<dyn MutationPolicy> = Arc::new(Policy { state: state.clone(), deny: mode == "deny" });
    user_context.set_mutation_policy_registry(move |_: &str| Some(policy.clone()));
    user_context.set_custom_event_sink(Sink { state: state.clone(), executor: executor.clone(), fail: mode == "audit" });

    let mut parent = if mode == "create" {
        let mut value = Q::documents().comment("Create a generated graph root")
            .purpose("Qualify mixed graph persistence and governance").new_entity(&user_context);
        value.update_name("new root").update_stamp("initial");
        value
    } else {
        ready(Q::documents().with_id_is(11).comment("Load the complete graph root")
            .purpose("Qualify mixed graph persistence and governance").execute_for_one(&user_context)).unwrap().unwrap()
    };
    let mut existing = ready(Q::entries().with_id_is(21).comment("Load the child to update")
        .purpose("Preserve its authoritative version for graph Save").execute_for_one(&user_context)).unwrap().unwrap();
    let mut removable = ready(Q::entries().with_id_is(22).comment("Load the child to delete")
        .purpose("Preserve its authoritative version for graph Save").execute_for_one(&user_context)).unwrap().unwrap();
    let mut added = Q::entries().comment("Create a child for graph composition")
        .purpose("Qualify create update and delete in one Save").new_entity(&user_context);
    added.update_document_id(parent.id()).update_note("added").update_quantity(3).update_stamp("initial");
    let mixed = !matches!(mode, "noop" | "root" | "delete" | "create");
    if mixed || mode == "root" { parent.update_name("changed"); }
    if mixed {
        existing.update_note(if mode == "repair" { "repair" } else { "updated" })
            .update_quantity(if mode == "bound" { 0 } else { 4 });
        removable.mark_for_deletion();
        parent.include_pending_mutations_from(&existing).unwrap();
        parent.include_pending_mutations_from(&removable).unwrap();
        parent.include_pending_mutations_from(&added).unwrap();
    } else if mode == "delete" {
        removable.mark_for_deletion();
        parent.include_pending_mutations_from(&removable).unwrap();
    } else if mode == "create" { parent.include_pending_mutations_from(&added).unwrap(); }
    else if mode == "noop" { parent.include_pending_mutations_from(&existing).unwrap(); }
    if mode == "stale" {
        executor.connection().lock().unwrap().execute_batch("UPDATE entry_data SET version=2 WHERE id=21").unwrap();
    }
    if mode == "provider" {
        executor.connection().lock().unwrap().execute_batch(
            "CREATE TRIGGER reject_new_entry BEFORE INSERT ON entry_data BEGIN SELECT RAISE(ABORT,'probe insert refused'); END;").unwrap();
    }
    let ledger = parent.entity_runtime_state();
    let pending_before = pending(ledger.as_ref());
    let retry_parent = parent.clone();
    let callback_ledger = ledger.clone();
    let callback_state = state.clone();
    let completion = case["completion"].as_str().unwrap().to_owned();
    let context = &user_context;
    let result = if case["send"].as_bool().unwrap() {
        ready(context.execute_in_send_transaction::<domain::ServiceRuntimeExecutor,_,_>(|scope| {
            Box::pin(transaction_body(scope,parent,callback_ledger,callback_state,completion,
                std::ptr::eq(scope.context(),context)))
        }))
    } else {
        ready(context.execute_in_transaction::<domain::ServiceRuntimeExecutor,_,_>(|scope| {
            Box::pin(transaction_body(scope,parent,callback_ledger,callback_state,completion,
                std::ptr::eq(scope.context(),context)))
        }))
    };
    let transaction_outcome = outcome(&result);
    let pending_after = pending(ledger.as_ref());
    let stored_before_retry = rows(&executor);
    let audit_count_before_retry = state.lock().unwrap().audits.len();
    let retried = if case["retry"].as_bool().unwrap() {
        let result = ready(retry_parent.audit_as("Retry the generated graph after rollback").save(&user_context));
        outcome(&result)
    } else { Json::Null };
    let pending_after_retry = pending(ledger.as_ref());
    let evidence: Vec<_> = user_context.last_fix_evidence().iter().map(|item| json!({
        "entity": item.entity_type, "path": item.model_path, "source": format!("{:?}", item.source),
        "label": item.source_label})).collect();
    let stored = rows(&executor);
    let state = state.lock().unwrap();
    json!({"id":case["id"],"outcome":transaction_outcome,"checks":state.checks,
        "resolutions":state.resolutions,"plans":state.plans,"audits":state.audits,
        "fixEvidence":evidence,"stored":stored,"inside":state.inside,
        "pendingBefore":pending_before,"pendingAfter":pending_after,
        "storedBeforeRetry":stored_before_retry,"auditCountBeforeRetry":audit_count_before_retry,
        "retry":retried,"pendingAfterRetry":pending_after_retry})
}

fn main() {
    let input = include_str!(env!("TEAQL_GENERATED_OUTER_TRANSACTION_CASES"));
    let corpus: Json = serde_json::from_str(input).unwrap();
    println!("{}", json!({"input": input, "cases": corpus["cases"].as_array().unwrap()
        .iter().map(observe).collect::<Vec<_>>()}));
}
