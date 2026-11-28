//! Current generated constant bootstrap, candidate queries and sample persistence.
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

struct Policy { state:Shared,deny_target:Arc<Mutex<String>> }
impl MutationPolicy for Policy {
    fn identity(&self) -> MutationPolicyIdentity {
        MutationPolicyIdentity::new("catalog-sample","1","catalog-sample-fixture-v1")
    }
    fn review(&self,_:&UserContext,plan:&MutationPlan) -> MutationDecision {
        let operations:Vec<_>=plan.operations.iter().map(|op| {
            let changed:std::collections::BTreeMap<_,_>=op.changed_values.iter()
                .map(|(key,value)|(key.to_owned(),value.to_json_value())).collect();
            json!({"kind":format!("{:?}",op.kind),"entity":op.entity.entity,
                "id":op.entity.id.to_json_value(),"version":op.original_version,"values":changed})
        }).collect();
        let mut state=self.state.lock().unwrap();state.execution_ids.push(plan.execution_id.clone());
        state.plans.push(json!({"root":plan.root_entity_type,"request":plan.request_key,"reason":plan.audit_reason,
            "executionPresent":!plan.execution_id.is_empty(),"operations":operations}));
        if *self.deny_target.lock().unwrap()==plan.root_entity_type {
            MutationDecision::deny("SAMPLE_DENIED","Application denied this sample aggregate",["sample"])
        } else {MutationDecision::allow()}
    }
}

fn rows(executor: &domain::DataServiceMutationExecutor) -> Json {
    let connection = executor.connection();
    let connection = connection.lock().unwrap();
    let mut result = serde_json::Map::new();
    for (name,table,order) in [("tenant","tenant_data","id"),("status","order_status_data","id"),
        ("document","document_data","id"),("person","person_data","id"),("entry","entry_data","id")] {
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
                        "id" | "tenant" | "document" | "version" | "quantity" | "status" | "active") {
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

struct Sink { state: Shared }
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
        let bootstrap = event.bootstrap_audit.as_ref().map(|value| json!({
            "actor":value.actor,"category":value.category,"reason":value.reason,
            "resultingVersion":value.resulting_version,"occurredAtMillis":value.occurred_at_millis}));
        state.audits.push(json!({"kind": format!("{:?}", event.kind), "entity": event.entity,
            "id": event.entity_id, "fields": fields, "trace": trace, "governance": governance,
            "bootstrap": bootstrap}));
        Ok(())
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


fn report(value:Result<domain::SampleDataReport,domain::SampleDataError>) -> Json {
    match value {
        Ok(value)=>json!({"ok":true,"generated":value.generated,
            "skipped":value.skipped.iter().map(|v|json!({"entity":v.entity,"reason":v.reason})).collect::<Vec<_>>(),"error":Json::Null}),
        Err(error)=>json!({"ok":false,"generated":Json::Null,"skipped":Json::Null,"error":error.to_string()}),
    }
}
fn candidates(user_context:&UserContext) -> Json {
    let drafts=ready(Q::documents().with_status_is_draft().order_by_id_asc()
        .comment("Read the Draft status candidate").purpose("Verify typed constant candidate filtering")
        .execute_for_list(user_context)).unwrap();
    let phases=ready(Q::documents().with_phase_is_not_done().order_by_id_asc()
        .comment("Read a scalar candidate exclusion").purpose("Verify scalar candidate filtering")
        .execute_for_list(user_context)).unwrap();
    let people=ready(Q::people().whose_status_is_draft().order_by_id_asc()
        .comment("Read a human status candidate").purpose("Verify semantic predicate vocabulary")
        .execute_for_list(user_context)).unwrap();
    json!({"drafts":drafts.data.iter().map(|value|json!({"id":value.id(),"predicate":value.status_is_draft(),
        "e":domain::E::document(value).status_is_draft().try_eval().unwrap()})).collect::<Vec<_>>(),
        "nonDone":phases.data.iter().map(|v|v.id()).collect::<Vec<_>>(),
        "people":people.data.iter().map(|v|v.id()).collect::<Vec<_>>()})
}
fn now_millis() -> u64 {
    std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap().as_millis() as u64
}
fn observe(case:&Json) -> Json {
    let started=now_millis();
    let mode=case["mode"].as_str().unwrap();
    eprintln!("catalog: case {mode} before runtime");
    let mut user_context=ready(domain::service_runtime(domain::ServiceRuntimeConfig {database_url:":memory:".into()})).unwrap();
    eprintln!("catalog: case {mode} runtime ready");
    let executor=user_context.require_resource::<domain::DataServiceMutationExecutor>().unwrap().clone();
    let state=Arc::new(Mutex::new(State::default()));let deny_target=Arc::new(Mutex::new(String::new()));
    let policy:Arc<dyn MutationPolicy>=Arc::new(Policy {state:state.clone(),deny_target:deny_target.clone()});
    user_context.set_mutation_policy_registry(move|_:&str|Some(policy.clone()));
    user_context.set_custom_event_sink(Sink {state:state.clone()});
    eprintln!("catalog: case {mode} before first schema");
    let first_schema=ready(user_context.ensure_schema());
    eprintln!("catalog: case {mode} first schema returned");
    let first=json!({"ok":first_schema.is_ok(),"error":first_schema.as_ref().err().map(error),"stored":rows(&executor)});
    if first_schema.is_err() {panic!("The valid catalog model must bootstrap");}
    if mode=="reconcile" {executor.connection().lock().unwrap().execute_batch(
        "UPDATE order_status_data SET name='drifted' WHERE id=11;").unwrap();}
    eprintln!("catalog: case {mode} before second schema");
    let second_schema=ready(user_context.ensure_schema());
    eprintln!("catalog: case {mode} second schema returned");
    let second=json!({"ok":second_schema.is_ok(),"error":second_schema.as_ref().err().map(error),"stored":rows(&executor)});
    if second_schema.is_err() {panic!("Repeat catalog bootstrap must complete");}
    if mode=="missing_root"||mode=="missing_constants" {
        executor.connection().lock().unwrap().execute_batch(if mode=="missing_root" {
            "PRAGMA foreign_keys=OFF; DELETE FROM tenant_data; PRAGMA foreign_keys=ON;"
        } else {"PRAGMA foreign_keys=OFF; DELETE FROM order_status_data; PRAGMA foreign_keys=ON;"}).unwrap();
    } else if mode=="deleted_constants" {executor.connection().lock().unwrap().execute_batch(
        "UPDATE order_status_data SET version=-ABS(version);").unwrap();}
    else if mode=="deny_document" {*deny_target.lock().unwrap()="Document".into();}
    else if mode=="deny_person" {*deny_target.lock().unwrap()="Person".into();}
    else if mode=="fail_document" {executor.connection().lock().unwrap().execute_batch(
        "CREATE TRIGGER refuse_sample BEFORE INSERT ON document_data BEGIN SELECT RAISE(ABORT,'sample insert refused'); END;").unwrap();}
    else if mode=="fail_entry" {executor.connection().lock().unwrap().execute_batch(
        "CREATE TRIGGER refuse_sample BEFORE INSERT ON entry_data BEGIN SELECT RAISE(ABORT,'sample insert refused'); END;").unwrap();}
    let before=rows(&executor);let mut rounds=Vec::new();
    for _ in 0..case["rounds"].as_u64().unwrap() {
        let scale=if case["scale"]=="Small" {domain::SampleDataScale::Small} else {domain::SampleDataScale::Tiny};
        eprintln!("catalog: case {mode} before sample round");
        let result=ready(domain::generate_sample_data(&user_context,domain::SampleDataPlan {scale,seed:case["seed"].as_u64().unwrap()}));
        eprintln!("catalog: case {mode} sample round returned");
        rounds.push(json!({"report":report(result),"stored":rows(&executor)}));
    }
    let candidate=candidates(&user_context);let stored=rows(&executor);let state=state.lock().unwrap();
    json!({"id":case["id"],"startedAtMillis":started,"finishedAtMillis":now_millis(),"schemaFirst":first,"schemaSecond":second,"beforeSamples":before,
        "rounds":rounds,"candidates":candidate,"stored":stored,"plans":state.plans,"audits":state.audits})
}
fn main() {
    let input=include_str!(env!("TEAQL_GENERATED_CATALOG_SAMPLE_CASES"));let corpus:Json=serde_json::from_str(input).unwrap();
    println!("{}",json!({"input":input,"cases":corpus["cases"].as_array().unwrap().iter().map(observe).collect::<Vec<_>>()}));
}
