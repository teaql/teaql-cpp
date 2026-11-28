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
    TypedEntityChecker, UserContext};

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

fn values_json(values: &teaql_runtime::EntityValues) -> Json {
    json!(values.iter().map(|(name,value)|(name.to_owned(),value.to_json_value()))
        .collect::<std::collections::BTreeMap<_,_>>())
}
fn observe(case: &Json) -> Json {
    let mode=case["mode"].as_str().unwrap();let entity=case["entity"].as_str().unwrap();
    let state=Arc::new(Mutex::new(State::default()));
    let logic=Logic { state:state.clone(),mode:mode.into() };
    let mut user_context=domain::module().into_context().with_active_root("Tenant",1)
        .with_context_fix_resolver(Resolver(state.clone()));
    user_context.set_locale_code(case["language"].as_str().unwrap()).unwrap();
    let mut registry=domain::checker_registry();
    registry.register(TypedEntityChecker::<PriorityDocument,_>::new(PriorityDocumentChecker::new(logic.clone())));
    registry.register(TypedEntityChecker::<PriorityEntry,_>::new(PriorityEntryChecker::new(logic)));
    user_context.set_checker_registry(registry);
    let mut fields=std::collections::BTreeMap::from([
        ("id".to_owned(),Value::U64(if entity=="PriorityEntry" {21} else {11})),
        ("version".to_owned(),Value::I64(1)),("created_by".to_owned(),Value::Text("seed".into())),
        ("stamp".to_owned(),Value::Text("old".into())),
        ("code".to_owned(),Value::Text(if mode=="code_bound" {"X"} else {"EDIT"}.into())),
    ]);
    let dirty=if entity=="PriorityEntry" {
        fields.insert("document".into(),Value::U64(11));
        fields.insert("note".into(),Value::Text(if mode=="repair" {"repair"} else {"updated"}.into()));
        fields.insert("quantity".into(),Value::I64(if mode=="bound" {0} else {4}));
        ["note","quantity","code"]
    } else {
        fields.insert("tenant".into(),Value::U64(1));
        fields.insert("name".into(),Value::Text(if mode=="bound" {"X"} else {"changed"}.into()));
        fields.insert("region".into(),Value::Text("south".into()));
        ["name","region","code"]
    };
    let mut values=teaql_runtime::EntityValues::from(fields);
    teaql_runtime::mark_entity_status(&mut values,CheckObjectStatus::Update);
    values.insert("_dirty_fields".into(),Value::List(dirty.into_iter().map(|name|Value::Text(name.into())).collect()));
    let before=values_json(&values);
    let result=user_context.check_and_fix_values(entity,&mut values);
    let result_error=result.as_ref().err().map(error);
    let evidence:Vec<_>=user_context.last_fix_evidence().iter().map(|item|json!({
        "entity":item.entity_type,"path":item.model_path,"source":format!("{:?}",item.source),"label":item.source_label})).collect();
    let state=state.lock().unwrap();
    json!({"id":case["id"],"ok":result.is_ok(),"error":result_error,"before":before,"after":values_json(&values),
        "checks":state.checks,"resolutions":state.resolutions,"fixEvidence":evidence})
}
fn main() {
    let input=include_str!(env!("TEAQL_GENERATED_INHERITED_CHECKER_CASES"));
    let corpus:Json=serde_json::from_str(input).unwrap();
    println!("{}",json!({"input":input,"cases":corpus["cases"].as_array().unwrap().iter().map(observe).collect::<Vec<_>>()}));
}
