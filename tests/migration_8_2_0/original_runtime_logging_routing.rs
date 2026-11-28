use serde_json::{Value as Json, json};
use std::{collections::BTreeMap, io::{self, BufRead}, sync::{Arc, Mutex}, time::{Duration, SystemTime}};
use teaql_core::{Record, SelectQuery, TraceKind, TraceNode, Value};
use teaql_data_service::{DataServiceCapabilities, DataServiceExecutor, DataServiceOperation, ExecutionMetadata, MutationExecutor, MutationRequest, MutationResult, QueryExecutor, QueryRequest, QueryResult, SqlExecutionOutcome, SqlParameterLogPolicy, SqlTelemetryState, Transaction, TransactionExecutor};
use teaql_runtime::{RawAuditEvent, RuntimeAttributeValue, RuntimeDiagnosticEvent, RuntimeLogger, RuntimeLoggingOptions, RuntimeOperation, RuntimeTelemetry, RuntimeTelemetryScope, SafeAuditEvent, SafeAuditEventSink, SqlLogOptions, UnifiedLogBuffer, UserContext};

fn flag(input: &Json, key: &str) -> bool { input[key].as_bool().unwrap() }
fn trace(nodes: &[TraceNode]) -> Json {
    json!(nodes.iter().map(|node| json!({"kind": format!("{:?}", node.kind), "name": node.entity_type, "detail": node.comment})).collect::<Vec<_>>())
}
fn metadata(input: &Json) -> ExecutionMetadata {
    let mut result = ExecutionMetadata::unrecorded_query(3);
    result.operation = [DataServiceOperation::Query, DataServiceOperation::Insert, DataServiceOperation::Update, DataServiceOperation::Delete, DataServiceOperation::Recover, DataServiceOperation::Batch, DataServiceOperation::Schema][input["operation"].as_u64().unwrap() as usize];
    result.backend = "sqlite".into();
    result.parameterized_query = Some("SELECT ?, ?, ?".into());
    result.debug_query = Some("UNTRUSTED PRIVATE-BUSINESS PASSWORD-CANARY".into());
    result.params = vec![Value::U64(17), Value::from("PRIVATE-BUSINESS"), Value::from("PASSWORD-CANARY")];
    result.comment = Some("root PRIVATE-BUSINESS PASSWORD-CANARY".into());
    result.trace_chain = vec![TraceNode::typed(TraceKind::Comment, "Probe", None, "shadow comment"), TraceNode::typed(TraceKind::Purpose, "Probe", None, "purpose PRIVATE-BUSINESS")];
    if flag(input, "lineage") { result.trace_chain.push(TraceNode::typed(TraceKind::AuditReason, "Probe", None, "lineage PRIVATE-BUSINESS PASSWORD-CANARY")); }
    if flag(input, "ancestry") { result.sql_log.request_trace_chain.push(TraceNode::typed(TraceKind::Request, "Probe", None, "root request PRIVATE-BUSINESS")); }
    result.sql_log.generated_sql = true;
    result.sql_log.parameter_policies = vec![SqlParameterLogPolicy::Plain, SqlParameterLogPolicy::Masked, SqlParameterLogPolicy::Credential];
    result.sql_log.execution_outcome = match input["outcome"].as_str().unwrap() { "success" => Some(SqlExecutionOutcome::Success), "failure" => Some(SqlExecutionOutcome::Failure), "cancelled" => Some(SqlExecutionOutcome::Cancelled), _ => None };
    result.sql_log.telemetry = Some(Arc::new(SqlTelemetryState {
        correlation: flag(input, "correlation").then(|| teaql_data_service::statement_telemetry::SqlExecutionCorrelation { trace_id: "0123456789abcdef0123456789abcdef".into(), span_id: "0123456789abcdef".into() }),
        mutation_lineage: vec![TraceNode::typed(TraceKind::AuditReason, "Probe", None, "stale lineage")],
    }));
    result.started_at = SystemTime::UNIX_EPOCH;
    result.ended_at = SystemTime::UNIX_EPOCH + Duration::from_nanos(1_000_001_500);
    result
}

#[derive(Clone)]
struct Provider(ExecutionMetadata);
impl DataServiceExecutor for Provider {
    type Error = io::Error;
    fn capabilities(&self) -> DataServiceCapabilities { Default::default() }
}
impl QueryExecutor for Provider {
    async fn query(&self, _: QueryRequest) -> Result<QueryResult, io::Error> { Ok(QueryResult { rows: vec![], metadata: self.0.clone() }) }
}
impl MutationExecutor for Provider {
    async fn mutate(&self, _: MutationRequest) -> Result<MutationResult, io::Error> { Err(io::Error::other("unused routing fixture mutation")) }
}
impl TransactionExecutor for Provider {
    type Tx<'a> = Self;
    async fn begin(&self) -> Result<Self, io::Error> { Ok(self.clone()) }
}
impl Transaction for Provider {
    type Error = io::Error;
    async fn commit(self) -> Result<(), io::Error> { Ok(()) }
    async fn rollback(self) -> Result<(), io::Error> { Ok(()) }
}

struct Scope;
impl RuntimeTelemetryScope for Scope {
    fn success(&mut self, _: BTreeMap<String, RuntimeAttributeValue>) {}
    fn failure(&mut self, _: &str) {}
}
struct Diagnostics { enabled: bool, events: Arc<Mutex<Vec<RuntimeDiagnosticEvent>>> }
impl RuntimeTelemetry for Diagnostics {
    fn start(&self, _: RuntimeOperation) -> Box<dyn RuntimeTelemetryScope> { Box::new(Scope) }
    fn records_sql_diagnostics(&self) -> bool { self.enabled }
    fn record_diagnostic(&self, event: RuntimeDiagnosticEvent) { self.events.lock().unwrap().push(event); }
}
struct Audit { events: Arc<Mutex<Vec<SafeAuditEvent>>>, reject: bool }
impl SafeAuditEventSink for Audit {
    fn on_safe_event(&self, _: &UserContext, event: &SafeAuditEvent) -> Result<(), teaql_runtime::RuntimeError> {
        self.events.lock().unwrap().push(event.clone());
        if self.reject { Err(teaql_runtime::RuntimeError::Transaction("PRIVATE-CUSTOM-SINK-ERROR".into())) } else { Ok(()) }
    }
}

async fn run(input: &Json) -> Json {
    let root = std::path::PathBuf::from(input["working_directory"].as_str().unwrap());
    let debug = flag(input, "debug");
    unsafe {
        std::env::set_var("TEAQL_LOG_ENDPOINT", "off");
        std::env::set_var("TEAQL_LOG_FORMAT", "debug");
        for key in ["TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS", "TEAQL_SQL_DEBUG_ENDPOINT", "TEAQL_AUDIT_DEBUG_ENDPOINT", "TEAQL_AUDIT_LOG", "TEAQL_SQL_LOG", "TEAQL_AUDIT_LOG_ENTITIES", "TEAQL_SQL_LOG_TABLES"] { std::env::remove_var(key); }
        if debug {
            std::env::set_var("TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS", "I_UNDERSTAND_SENSITIVE_DATA_MAY_BE_WRITTEN_TO_DISK");
            std::env::set_var("TEAQL_AUDIT_LOG", "_full_with_payload");
            std::env::set_var("TEAQL_AUDIT_DEBUG_ENDPOINT", root.join("sensitive.log"));
        }
    }
    let logger = Arc::new(RuntimeLogger::new(RuntimeLoggingOptions {
        working_directory: Some(root.clone()), log_format: Some(input["format"].as_str().unwrap().into()),
        environment: Some(BTreeMap::from([("TEAQL_LOG_ENDPOINT".into(), "runtime.log".into())])), ..Default::default()
    }).unwrap());
    let diagnostics = Arc::new(Mutex::new(Vec::new()));
    let custom = Arc::new(Mutex::new(Vec::new()));
    let mut user_context = UserContext::new_with_logger(logger.clone()).with_runtime_telemetry(Arc::new(Diagnostics { enabled: flag(input, "diagnostics"), events: diagnostics.clone() }));
    let buffer = UnifiedLogBuffer::default();
    user_context.insert_resource(buffer.clone());
    if !flag(input, "logging") { user_context.set_sql_log_options(SqlLogOptions::disabled()); }
    if flag(input, "failure") {
        std::fs::remove_file(root.join("runtime.log")).unwrap();
        std::fs::create_dir(root.join("runtime.log")).unwrap();
    }
    let ok = if input["mode"] == "sql" {
        user_context.insert_resource(Provider(metadata(input)));
        let query = QueryRequest::from_query(SelectQuery::new("Probe").comment("inspect routing").purpose("verify runtime routing")).unwrap();
        user_context.execute_in_transaction::<Provider, _, _>(move |transaction| Box::pin(async move { transaction.query(query).await.map(|_| ()) })).await.is_ok()
    } else {
        user_context = user_context.with_metadata(teaql_runtime::InMemoryMetadataStore::new().with_entity(teaql_core::EntityDescriptor::new("Customer").audit_mask_fields(vec!["name".into()]))).with_custom_event_sink(Audit { events: custom.clone(), reject: flag(input, "reject") });
        let mut event = RawAuditEvent::created("Customer", Record::from([("id".into(), Value::U64(42)), ("name".into(), Value::from("PRIVATE-AUDIT-BUSINESS")), ("address".into(), Value::from("1 Runtime Road")), ("password".into(), Value::from("PASSWORD-CANARY"))]));
        event.trace_chain.push(TraceNode::typed(TraceKind::AuditReason, "Customer", None, "change PRIVATE-AUDIT-BUSINESS PASSWORD-CANARY"));
        user_context.send_event(event).is_ok()
    };
    let diagnostics = diagnostics.lock().unwrap().iter().map(|event| {
        let attributes: serde_json::Map<String, Json> = event.attributes.iter().map(|(key, value)| (key.clone(), match value {
            RuntimeAttributeValue::String(value) => json!(value), RuntimeAttributeValue::Integer(value) => json!(value), RuntimeAttributeValue::Float(value) => json!(value), RuntimeAttributeValue::Boolean(value) => json!(value),
        })).collect();
        json!({"trace_id": event.correlation.trace_id, "span_id": event.correlation.span_id, "attributes": attributes})
    }).collect::<Vec<_>>();
    let custom = custom.lock().unwrap().iter().flat_map(|event| event.fields.iter().map(|field| json!({"field": field.name, "value": field.value, "masked": field.masked, "truncated": field.truncated}))).collect::<Vec<_>>();
    let unified = buffer.entries.lock().unwrap().iter().map(|entry| trace(&entry.trace_chain)).collect::<Vec<_>>();
    json!({"ok": ok, "log_count": user_context.sql_logs().len(), "unified": unified, "diagnostics": diagnostics, "custom": custom})
}

#[tokio::main(flavor = "current_thread")]
async fn main() {
    let line = io::stdin().lock().lines().next().unwrap().unwrap();
    let input: Json = serde_json::from_str(&line).unwrap();
    println!("TEAQL_PROBE_RESULT {}", run(&input).await);
}
