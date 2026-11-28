//! Public transaction metadata routing and safe SQL diagnostic projection.
use serde_json::{Value as Json, json};
use std::{collections::BTreeMap, io::{self, BufRead}, sync::{Arc, Mutex}, time::{Duration, SystemTime}};
use teaql_core::{QueryRequestTraceNode, SelectQuery, TraceKind, TraceNode, Value};
use teaql_data_service::{DataServiceCapabilities, DataServiceExecutor, DataServiceOperation,
    ExecutionMetadata, MutationExecutor, MutationRequest, MutationResult, QueryExecutor,
    QueryRequest, QueryResult, SqlExecutionOutcome, SqlParameterLogPolicy as Policy,
    SqlTelemetryState, Transaction, TransactionExecutor};
use teaql_runtime::{RuntimeAttributeValue, RuntimeDiagnosticEvent, RuntimeLogger,
    RuntimeLoggingOptions, RuntimeOperation, RuntimeTelemetry, RuntimeTelemetryScope,
    SqlLogEntry, SqlLogOptions, UnifiedLogBuffer, UserContext};

fn trace(nodes:&[TraceNode])->Json {
    json!(nodes.iter().map(|n|json!({"kind":if n.kind==TraceKind::AuditReason{"audit_reason".into()}
        else{format!("{:?}",n.kind).to_ascii_lowercase()},"name":n.entity_type,"detail":n.comment})).collect::<Vec<_>>())
}
fn metadata(scenario:&str,correlation:bool)->ExecutionMetadata {
    let mut m=ExecutionMetadata::unrecorded_query(3);
    m.backend="sqlite".into();m.parameterized_query=Some("SELECT ?, ?, ?".into());
    m.debug_query=Some("UNTRUSTED PRIVATE-BUSINESS PASSWORD-CANARY".into());
    m.params=vec![Value::from("PUBLIC-VALUE"),Value::from("PRIVATE-BUSINESS"),Value::from("PASSWORD-CANARY")];
    let intent="intent PUBLIC-VALUE PRIVATE-BUSINESS PASSWORD-CANARY";
    m.comment=Some(intent.into());
    m.trace_chain=vec![TraceNode::typed(TraceKind::Comment,"Probe",None,"descendant shadow"),
        TraceNode::typed(TraceKind::Purpose,"Probe",None,intent),
        TraceNode::typed(TraceKind::AuditReason,"Probe",None,intent)];
    m.sql_log.request_trace_chain=vec![TraceNode::typed(TraceKind::Request,"Probe",None,intent)];
    m.sql_log.request_tree=Some(vec![QueryRequestTraceNode{id:0,parent_id:None,kind:TraceKind::Request,
        name:"scope PRIVATE-BUSINESS".into(),detail:intent.into(),
        method:Some("read_PUBLIC-VALUE_PRIVATE-BUSINESS_PASSWORD-CANARY".into())},
        QueryRequestTraceNode{id:1,parent_id:Some(0),kind:TraceKind::Relation,name:"children".into(),
            detail:"nested PASSWORD-CANARY".into(),method:None}].into());
    m.sql_log.generated_sql=true;m.sql_log.database_kind=Some("sqlite".into());
    m.sql_log.parameter_policies=vec![Policy::Plain,Policy::Masked,Policy::Credential];
    m.sql_log.execution_outcome=Some(SqlExecutionOutcome::Success);
    m.sql_log.telemetry=Some(Arc::new(SqlTelemetryState{
        correlation:correlation.then(||teaql_data_service::statement_telemetry::SqlExecutionCorrelation{
            trace_id:"0123456789abcdef0123456789abcdef".into(),span_id:"0123456789abcdef".into()}),
        mutation_lineage:vec![TraceNode::typed(TraceKind::AuditReason,"Probe",None,"stale lineage")]}));
    m.started_at=SystemTime::UNIX_EPOCH;m.ended_at=m.started_at+Duration::from_nanos(1_000_001_500);
    match scenario {
        "unknown_policy"=>m.sql_log.parameter_policies.clear(),
        "short_policy"=>{m.sql_log.parameter_policies.pop();},
        "long_policy"=>m.sql_log.parameter_policies.push(Policy::Plain),
        "short_mask"=>m.sql_log.masked_parameters=vec![false],
        "raw_safe"=>m.sql_log.generated_sql=false,
        "raw_literal"=>{m.sql_log.generated_sql=false;m.parameterized_query=Some("SELECT 'PUBLIC-VALUE', ?, ?, ? -- PASSWORD-CANARY".into());},
        "previous_omission"=>m.sql_log.omission_reason=Some("untrusted PASSWORD-CANARY".into()),
        "missing_bind"=>m.parameterized_query=Some("SELECT ?, ?, ?, ?".into()),
        "unused_bind"=>m.parameterized_query=Some("SELECT ?, ?".into()),
        "unknown_dialect"=>m.sql_log.database_kind=Some("opaque".into()),
        "unicode"=>{m.params[1]=Value::from("\u{79d8}\u{5bc6}\u{1f511}");m.comment=Some("intent \u{79d8}\u{5bc6}\u{1f511} PASSWORD-CANARY".into());},
        "nested_credential"=>m.params[0]=Value::Json(json!({"password":"NESTED-CREDENTIAL","label":"PUBLIC-VALUE"})),
        "reverse_time"=>{m.started_at=SystemTime::UNIX_EPOCH+Duration::from_secs(3);m.ended_at=SystemTime::UNIX_EPOCH;},
        "huge_time"=>m.ended_at=SystemTime::UNIX_EPOCH+Duration::from_secs(10_000_000_000_000),
        "result_max"=>m.result_count=Some(usize::MAX),
        "affected_max"=>{m.result_count=None;m.affected_rows=Some(u64::MAX);m.operation=DataServiceOperation::Update;},
        "failure"=>m.sql_log.execution_outcome=Some(SqlExecutionOutcome::Failure),
        "cancelled"=>m.sql_log.execution_outcome=Some(SqlExecutionOutcome::Cancelled),
        "batch_children"=>{m.statements=vec![metadata("baseline",correlation),metadata("failure",correlation)];},
        "no_metadata"=>{m.result_count=None;m.sql_log.execution_outcome=None;m.sql_log.request_tree=None;},
        _=>(),
    }
    m
}
fn source_snapshot(m:&ExecutionMetadata)->Json {
    json!({"params":m.params.iter().map(Value::to_json_value).collect::<Vec<_>>(),
        "tree":m.sql_log.request_tree.as_deref().map(QueryRequestTraceNode::to_json_value),
        "lineage":m.sql_log.telemetry.as_ref().map(|s|trace(&s.mutation_lineage)),
        "trace":trace(&m.trace_chain),"comment":m.comment,"debug":m.debug_query,
        "children":m.statements.iter().map(source_snapshot).collect::<Vec<_>>()})
}
fn entry(e:&SqlLogEntry)->Json {
    json!({"sql":e.sql,"debug":e.debug_sql,"pretty":e.pretty_sql,
        "params":e.params.iter().map(Value::to_json_value).collect::<Vec<_>>(),
        "comment":e.comment,"purpose":e.purpose,"audit_reason":e.audit_reason,
        "trace":trace(&e.trace_chain),"path":trace(&e.trace_path),
        "tree":e.log_context.request_tree.as_deref().map(QueryRequestTraceNode::to_json_value),
        "lineage":e.log_context.telemetry.as_ref().map(|s|trace(&s.mutation_lineage)),
        "mode":e.log_context.mode,"omission":e.log_context.omission_reason,
        "masks":e.log_context.masked_parameters,"result_count":e.result_count,"affected_rows":e.affected_rows,
        "summary":e.result_summary,"elapsed_us":e.elapsed.as_micros().min(i64::MAX as u128) as i64})
}
#[derive(Clone)]
struct Provider(Arc<ExecutionMetadata>);
impl DataServiceExecutor for Provider {type Error=io::Error;fn capabilities(&self)->DataServiceCapabilities{Default::default()}}
impl QueryExecutor for Provider {async fn query(&self,_:QueryRequest)->Result<QueryResult,io::Error>{Ok(QueryResult{rows:vec![],metadata:(*self.0).clone()})}}
impl MutationExecutor for Provider {async fn mutate(&self,_:MutationRequest)->Result<MutationResult,io::Error>{panic!("unused mutation")}}
impl TransactionExecutor for Provider {type Tx<'a>=Self;async fn begin(&self)->Result<Self,io::Error>{Ok(self.clone())}}
impl Transaction for Provider {type Error=io::Error;async fn commit(self)->Result<(),io::Error>{Ok(())}async fn rollback(self)->Result<(),io::Error>{Ok(())}}
struct Scope;
impl RuntimeTelemetryScope for Scope {fn success(&mut self,_:BTreeMap<String,RuntimeAttributeValue>){}fn failure(&mut self,_:&str){}}
struct Diagnostics {enabled:bool,scenario:String,events:Arc<Mutex<Vec<RuntimeDiagnosticEvent>>>}
impl RuntimeTelemetry for Diagnostics {
    fn start(&self,_:RuntimeOperation)->Box<dyn RuntimeTelemetryScope>{Box::new(Scope)}
    fn records_sql_diagnostics(&self)->bool{if self.scenario=="capability_fault"{panic!("controlled capability fault");}self.enabled}
    fn record_diagnostic(&self,event:RuntimeDiagnosticEvent){if self.scenario=="sink_fault"{panic!("controlled sink fault");}self.events.lock().unwrap().push(event);}
}
async fn observe(input:&Json)->Json {
    let scenario=input["scenario"].as_str().unwrap();
    let diagnostics=Arc::new(Mutex::new(Vec::new()));
    let logger=Arc::new(RuntimeLogger::new(RuntimeLoggingOptions{environment:Some(BTreeMap::from([("TEAQL_LOG_ENDPOINT".into(),"off".into())])),..Default::default()}).unwrap());
    let mut user_context=UserContext::new_with_logger(logger).with_runtime_telemetry(Arc::new(Diagnostics{
        enabled:input["diagnostics"].as_bool().unwrap(),scenario:scenario.into(),events:diagnostics.clone()}));
    let buffer=UnifiedLogBuffer::default();user_context.insert_resource(buffer.clone());
    if !input["logging"].as_bool().unwrap(){user_context.set_sql_log_options(SqlLogOptions::disabled());}
    let source=Arc::new(metadata(scenario,input["correlation"].as_bool().unwrap()));
    let before=source_snapshot(&source);user_context.insert_resource(Provider(source.clone()));
    let request=QueryRequest::from_query(SelectQuery::new("Probe").comment("Inspect safe metadata").purpose("Qualify diagnostic privacy")).unwrap();
    let ok=user_context.execute_in_transaction::<Provider,_,_>(move|tx|Box::pin(async move{tx.query(request).await.map(|_|())})).await.is_ok();
    let logs=user_context.sql_logs().iter().map(entry).collect::<Vec<_>>();
    let unified=buffer.entries.lock().unwrap().iter().map(|e|match &e.payload{
        teaql_runtime::LogPayload::Sql(value)=>entry(value),_=>panic!("unexpected non-SQL record")}).collect::<Vec<_>>();
    let events=diagnostics.lock().unwrap().iter().map(|e|{
        let attributes=e.attributes.iter().map(|(k,v)|(k.clone(),match v{
            RuntimeAttributeValue::String(v)=>json!(v),RuntimeAttributeValue::Integer(v)=>json!(v),
            RuntimeAttributeValue::Float(v)=>json!(v),RuntimeAttributeValue::Boolean(v)=>json!(v)})).collect::<serde_json::Map<_,_>>();
        json!({"trace_id":e.correlation.trace_id,"span_id":e.correlation.span_id,"attributes":attributes})}).collect::<Vec<_>>();
    json!({"ok":ok,"source_unchanged":before==source_snapshot(&source),"logs":logs,"unified":unified,"diagnostics":events})
}
#[tokio::main(flavor="current_thread")]
async fn main(){
    std::panic::set_hook(Box::new(|_|{}));
    let input:Json=serde_json::from_str(&io::stdin().lock().lines().next().unwrap().unwrap()).unwrap();
    unsafe {
        for key in ["TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS","TEAQL_SQL_DEBUG_ENDPOINT","TEAQL_AUDIT_DEBUG_ENDPOINT"]{std::env::remove_var(key);}
        std::env::set_var("TEAQL_LOG_ENDPOINT","off");
        if input["scenario"]=="debug_opt_in" {std::env::set_var("TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS","I_UNDERSTAND_SENSITIVE_DATA_MAY_BE_WRITTEN_TO_DISK");}
    }
    println!("TEAQL_PROBE_RESULT {}",observe(&input).await);
}
