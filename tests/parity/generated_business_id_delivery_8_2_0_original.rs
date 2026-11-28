//! Actual generated Business IDs through graph Save and persistent SQLite allocation.
extern crate teaql_runtime;
use domain::{AuditedSave as _, Document, DocumentChecker, DocumentCheckerLogic,
    Entry, EntryChecker, EntryCheckerLogic, SerialRecord, SerialRecordChecker, SerialRecordCheckerLogic,
    DocumentNumber, SerialNumber, Q};
use serde_json::{json, Value as Json};
use std::{future::Future, sync::{Arc, Mutex}, task::{Context, Poll, Waker}};
use teaql_core::{Entity, Value};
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

impl SerialRecordCheckerLogic for Logic {
    fn fix_serial_record(&self, _: &UserContext, entity: &mut SerialRecord, status: CheckObjectStatus,
        _: &ObjectLocation, _: &mut CheckResults) {
        self.state.lock().unwrap().checks.push(format!("fix:SerialRecord:{}:{}:{}",
            entity.id(), status.as_str(), entity.name()));
    }
    fn check_serial_record(&self, _: &UserContext, entity: &SerialRecord, status: CheckObjectStatus,
        _: &ObjectLocation, _: &mut CheckResults) {
        self.state.lock().unwrap().checks.push(format!("check:SerialRecord:{}:{}:{}",
            entity.id(), status.as_str(), entity.name()));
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
    for (name, table, order) in [("documents", "document_data", "id"),
        ("entries", "entry_data", "id"), ("records", "serial_record_data", "id"),
        ("allocations", "teaql_business_id_space", "scope_key")] {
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
                        "id" | "tenant" | "document" | "version" | "quantity" | "current_level") {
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

fn definition(value: teaql_core::business_id::BusinessIdDefinition) -> Json {
    json!({"field":value.field_name,"profile":value.profile,"prefix":value.prefix,
        "namespace":value.namespace,"splitByDate":value.split_by_date,
        "preserveDigits":value.preserve_digits,"separator":value.separator})
}

fn constructors() -> Vec<Json> {
    ["", "   ", "  EXTERNAL-123  "].into_iter().map(|input| {
        match DocumentNumber::new(input) {
            Ok(value) => json!({"input":input,"ok":true,"value":value.as_str(),
                "storage":Value::from(&value).to_json_value(),"error":Json::Null}),
            Err(error) => json!({"input":input,"ok":false,"value":Json::Null,
                "storage":Json::Null,"error":error}),
        }
    }).collect()
}

fn new_document(user_context: &UserContext, name: &str) -> Document {
    let mut parent = Q::documents().comment("Create a generated Business-ID graph")
        .purpose("Qualify typed identity allocation and graph persistence").new_entity(user_context);
    parent.update_name(name).update_stamp("initial");
    let mut child = Q::entries().comment("Create a graph child")
        .purpose("Qualify generated graph identity and audit").new_entity(user_context);
    child.update_document_id(parent.id()).update_note("added").update_quantity(3).update_stamp("initial");
    parent.include_pending_mutations_from(&child).unwrap();
    parent
}

fn new_record(user_context: &UserContext, name: &str) -> SerialRecord {
    let mut value = Q::serial_records().comment("Create a legacy Business-ID aggregate")
        .purpose("Qualify the explicit portable sequence profile").new_entity(user_context);
    value.update_name(name);
    value
}

fn document_result(result: &Result<Document,RuntimeError>) -> Json {
    match result {
        Ok(value) => json!({"ok":true,"id":value.id(),"version":value.version(),
            "number":value.document_number().as_str(),"error":Json::Null}),
        Err(value) => json!({"ok":false,"id":Json::Null,"version":Json::Null,
            "number":Json::Null,"error":error(value)}),
    }
}
fn record_result(result: &Result<SerialRecord,RuntimeError>) -> Json {
    match result {
        Ok(value) => json!({"ok":true,"id":value.id(),"version":value.version(),
            "number":value.serial_number().as_str(),"error":Json::Null}),
        Err(value) => json!({"ok":false,"id":Json::Null,"version":Json::Null,
            "number":Json::Null,"error":error(value)}),
    }
}

fn observe(case: &Json) -> Json {
    let mode = case["mode"].as_str().unwrap();
    let permuted = case["profile"] == "permuted";
    let mut user_context = ready(domain::service_runtime(domain::ServiceRuntimeConfig {
        database_url: ":memory:".into(),
    })).unwrap();
    if mode != "root_missing" { ready(user_context.ensure_schema()).unwrap(); }
    user_context.set_internal_id_generator(AtomicCounterIdGenerator::new(100));
    user_context.insert_resource(teaql_runtime::BusinessDate("2026-09-20".parse().unwrap()));
    let executor = user_context.require_resource::<domain::DataServiceMutationExecutor>().unwrap().clone();
    if mode == "key_missing" {
        user_context.set_business_id_service(teaql_runtime::BusinessIdService::new(
            domain::DataServiceBusinessIdAllocator::from_executor(executor.clone())));
    }
    let state = Arc::new(Mutex::new(State::default()));
    let logic = Logic { state: state.clone(), mode: mode.into() };
    let mut registry = domain::checker_registry();
    registry.register(TypedEntityChecker::<Document,_>::new(DocumentChecker::new(logic.clone())));
    registry.register(TypedEntityChecker::<Entry,_>::new(EntryChecker::new(logic.clone())));
    registry.register(TypedEntityChecker::<SerialRecord,_>::new(SerialRecordChecker::new(logic)));
    user_context.set_checker_registry(registry);
    user_context = user_context.with_context_fix_resolver(Resolver(state.clone()));
    let policy: Arc<dyn MutationPolicy> = Arc::new(Policy { state: state.clone(), deny: false });
    user_context.set_mutation_policy_registry(move |_: &str| Some(policy.clone()));
    user_context.set_custom_event_sink(Sink { state: state.clone(), executor: executor.clone(), fail: false });
    let before_rows = rows(&executor);
    let (before, first, after_first, second, after_second, lookup) = if permuted {
        let mut parent = new_document(&user_context,"new root");
        if mode == "preset" { parent.update_document_number(DocumentNumber::new("  EXTERNAL-123  ").unwrap()); }
        let ledger = parent.entity_runtime_state();
        let before = pending(ledger.as_ref());
        if mode == "provider" { executor.connection().lock().unwrap().execute_batch(
            "CREATE TRIGGER reject_business_id BEFORE INSERT ON document_data BEGIN SELECT RAISE(ABORT,'probe insert refused'); END;").unwrap(); }
        let result = ready(parent.clone().audit_as("Save generated Business IDs").save(&user_context));
        let first = document_result(&result);
        let after_first = pending(ledger.as_ref());
        let mut second = Json::Null;
        if mode == "provider" {
            executor.connection().lock().unwrap().execute_batch("DROP TRIGGER reject_business_id").unwrap();
            second = document_result(&ready(parent.audit_as("Continue generated Business IDs").save(&user_context)));
        } else if mode == "immutable" {
            let mut loaded = ready(Q::documents().with_id_is(result.as_ref().unwrap().id())
                .comment("Load the persisted Business ID").purpose("Check identifier immutability")
                .execute_for_one(&user_context)).unwrap().unwrap();
            loaded.update_document_number(DocumentNumber::new("REPLACED").unwrap());
            second = document_result(&ready(loaded.audit_as("Continue generated Business IDs").save(&user_context)));
        } else if mode == "next" || mode == "day" {
            if mode == "day" { user_context.insert_resource(teaql_runtime::BusinessDate("2026-09-21".parse().unwrap())); }
            second = document_result(&ready(new_document(&user_context,"second root")
                .audit_as("Continue generated Business IDs").save(&user_context)));
        }
        let lookup = if first["ok"] == true || second["ok"] == true {
            let number = if first["ok"] == true { first["number"].as_str().unwrap() }
                else { second["number"].as_str().unwrap() };
            let found = ready(Q::document_by_document_number(DocumentNumber::new(number).unwrap())
                .comment("Look up a generated Business ID").purpose("Verify typed identifier persistence")
                .execute_for_one(&user_context)).unwrap();
            found.map(|v| json!({"id":v.id(),"number":v.document_number().as_str()}))
                .unwrap_or(Json::Null)
        } else { Json::Null };
        (before,first,after_first,second,pending(ledger.as_ref()),lookup)
    } else {
        let mut parent = new_record(&user_context,"new record");
        if mode == "preset" { parent.update_serial_number(SerialNumber::new("  EXTERNAL-123  ").unwrap()); }
        let ledger = parent.entity_runtime_state();
        let before = pending(ledger.as_ref());
        if mode == "provider" { executor.connection().lock().unwrap().execute_batch(
            "CREATE TRIGGER reject_business_id BEFORE INSERT ON serial_record_data BEGIN SELECT RAISE(ABORT,'probe insert refused'); END;").unwrap(); }
        let result = ready(parent.clone().audit_as("Save generated Business IDs").save(&user_context));
        let first = record_result(&result);
        let after_first = pending(ledger.as_ref());
        let mut second = Json::Null;
        if mode == "provider" {
            executor.connection().lock().unwrap().execute_batch("DROP TRIGGER reject_business_id").unwrap();
            second = record_result(&ready(parent.audit_as("Continue generated Business IDs").save(&user_context)));
        } else if mode == "immutable" {
            let mut loaded = ready(Q::serial_records().with_id_is(result.as_ref().unwrap().id())
                .comment("Load the persisted Business ID").purpose("Check identifier immutability")
                .execute_for_one(&user_context)).unwrap().unwrap();
            loaded.update_serial_number(SerialNumber::new("REPLACED").unwrap());
            second = record_result(&ready(loaded.audit_as("Continue generated Business IDs").save(&user_context)));
        } else if mode == "next" || mode == "day" {
            if mode == "day" { user_context.insert_resource(teaql_runtime::BusinessDate("2026-09-21".parse().unwrap())); }
            second = record_result(&ready(new_record(&user_context,"second record")
                .audit_as("Continue generated Business IDs").save(&user_context)));
        }
        let lookup = if first["ok"] == true || second["ok"] == true {
            let number = if first["ok"] == true { first["number"].as_str().unwrap() }
                else { second["number"].as_str().unwrap() };
            let found = ready(Q::serial_record_by_serial_number(SerialNumber::new(number).unwrap())
                .comment("Look up a generated Business ID").purpose("Verify typed identifier persistence")
                .execute_for_one(&user_context)).unwrap();
            found.map(|v| json!({"id":v.id(),"number":v.serial_number().as_str()}))
                .unwrap_or(Json::Null)
        } else { Json::Null };
        (before,first,after_first,second,pending(ledger.as_ref()),lookup)
    };
    let evidence: Vec<_> = user_context.last_fix_evidence().iter().map(|item| json!({
        "entity": item.entity_type, "path": item.model_path, "source": format!("{:?}", item.source),
        "label": item.source_label})).collect();
    let stored = rows(&executor);
    let state = state.lock().unwrap();
    json!({"id":case["id"],"before":before,"first":first,"afterFirst":after_first,
        "second":second,"afterSecond":after_second,"lookup":lookup,"checks":state.checks,
        "resolutions":state.resolutions,"plans":state.plans,"audits":state.audits,
        "fixEvidence":evidence,"beforeRows":before_rows,"stored":stored})
}

fn main() {
    let input = include_str!(env!("TEAQL_GENERATED_BUSINESS_ID_CASES"));
    let corpus: Json = serde_json::from_str(input).unwrap();
    println!("{}",json!({"input":input,
        "definitions":[definition(DocumentNumber::definition()),definition(SerialNumber::definition())],
        "constructors":constructors(),
        "cases":corpus["cases"].as_array().unwrap().iter().map(observe).collect::<Vec<_>>()}));
}
