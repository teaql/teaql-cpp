//! Public buffered transaction stream and optional diagnostic observations.
use futures_util::{FutureExt, StreamExt};
use serde_json::{Value as Json, json};
use std::{collections::BTreeMap, future::{poll_fn, Future}, io::{self, BufRead},
          sync::{Arc, Mutex}, task::Poll};
use teaql_core::{CompactRow, DataType, EntityDescriptor, PropertyDescriptor, SelectQuery, Value};
use teaql_data_service::{DataServiceOperation, ExecutionMetadata, ExecutionObserver, QueryRequest,
    SchemaProvider, SqlExecutionOutcome, StreamQueryExecutor, TransactionExecutor};
use teaql_data_service::statement_telemetry::{SqlExecutionCorrelation, SqlStatementTelemetry,
    SqlStatementTelemetryScope, with_sql_statement_telemetry_scope};
use teaql_sql::{CompiledQuery, DatabaseKind, SqlDataServiceExecutor, SqlDialect, SqlExecutorError,
    SqlTransaction, SqlTransactionTransport, SqlTransport, quote_identifier_if_needed};

#[derive(Default)]
struct State {
    rows: usize, outcome: String, fault: String, provider_calls: usize, native_polls: usize,
    native_closed: bool, native_active: Vec<bool>, active: bool,
    scope_starts: usize, scope_finishes: Vec<String>, scope_drops: usize,
    observations: Vec<Json>, release_before_finish: bool, release_before_sink: bool,
}
fn outcome(value: SqlExecutionOutcome) -> &'static str {
    match value { SqlExecutionOutcome::Success=>"success", SqlExecutionOutcome::Failure=>"failure",
                  SqlExecutionOutcome::Cancelled=>"cancelled" }
}
struct Scope(Arc<Mutex<State>>);
impl SqlStatementTelemetryScope for Scope {
    fn correlation(&self) -> Option<SqlExecutionCorrelation> {
        Some(SqlExecutionCorrelation { trace_id:"buffer_trace".into(),span_id:"buffer_span".into() })
    }
    fn with_context(&self, callback:&mut dyn FnMut()) {
        struct Restore(Arc<Mutex<State>>,bool);
        impl Drop for Restore { fn drop(&mut self) {self.0.lock().unwrap().active=self.1;} }
        let previous={let mut state=self.0.lock().unwrap();let old=state.active;state.active=true;old};
        let _restore=Restore(self.0.clone(),previous);
        callback();
    }
    fn finish(&self, value:SqlExecutionOutcome) {
        let fail={let mut state=self.0.lock().unwrap();
            state.release_before_finish &= state.native_polls==0 || state.native_closed;
            state.scope_finishes.push(outcome(value).into());state.fault=="finish"};
        if fail { panic!("controlled statement finish fault"); }
    }
}
impl Drop for Scope {fn drop(&mut self){self.0.lock().unwrap().scope_drops+=1;}}
struct Factory(Arc<Mutex<State>>);
impl SqlStatementTelemetry for Factory {
    fn start(&self,_:&str,_:DataServiceOperation)->Box<dyn SqlStatementTelemetryScope> {
        let fail={let mut state=self.0.lock().unwrap();state.scope_starts+=1;state.fault=="start"};
        if fail {panic!("controlled statement start fault");}
        Box::new(Scope(self.0.clone()))
    }
}
#[derive(Clone)]
struct Transport(Arc<Mutex<State>>);
struct NativeGuard(Arc<Mutex<State>>);
impl Drop for NativeGuard {fn drop(&mut self){self.0.lock().unwrap().native_closed=true;}}
impl SqlTransport for Transport {
    type Error=io::Error;
    async fn fetch_all_compact_sql(&self,_:&CompiledQuery)->Result<Vec<CompactRow>,io::Error> {
        {self.0.lock().unwrap().provider_calls+=1;}
        let _guard=NativeGuard(self.0.clone());
        poll_fn(|_|{
            let mut state=self.0.lock().unwrap();state.native_polls+=1;
            let active=state.active;state.native_active.push(active);
            match state.outcome.as_str(){
                "pending"=>Poll::Pending,
                "error"=>Poll::Ready(Err(io::Error::other("NATIVE_FAILURE"))),
                _=>Poll::Ready(Ok((1..=state.rows).map(|id|CompactRow::from_map(
                    BTreeMap::from([("id".into(),Value::I64(id as i64))]))).collect()))
            }
        }).await
    }
    async fn execute_sql(&self,_:&CompiledQuery)->Result<u64,io::Error>{panic!("unused mutation")}
}
impl SqlTransaction for Transport {
    type Error=io::Error;
    async fn commit_sql(self)->Result<(),io::Error>{Ok(())}
    async fn rollback_sql(self)->Result<(),io::Error>{Ok(())}
}
impl SqlTransactionTransport for Transport {
    type Tx<'a>=Self;
    async fn begin_sql(&self)->Result<Self,io::Error>{Ok(self.clone())}
}
struct Dialect;
impl SqlDialect for Dialect {
    fn kind(&self)->DatabaseKind{DatabaseKind::Sqlite}
    fn quote_ident(&self,name:&str)->String{quote_identifier_if_needed(name,'"')}
    fn placeholder(&self,_:usize)->String{"?".into()}
}
struct Schema(Arc<EntityDescriptor>);
impl SchemaProvider for Schema {
    fn get_entity(&self,name:&str)->Option<Arc<EntityDescriptor>>{
        (name==self.0.name).then(||self.0.clone())
    }
}
fn ready<F:Future>(future:F)->F::Output {future.now_or_never().expect("fixture begin is ready")}
fn observe(input:&Json)->Json {
    let state=Arc::new(Mutex::new(State {rows:input["rows"].as_u64().unwrap() as usize,
        outcome:input["outcome"].as_str().unwrap().into(),fault:input["fault"].as_str().unwrap().into(),
        release_before_finish:true,release_before_sink:true,..Default::default()}));
    let entity=EntityDescriptor::new("Probe").table_name("probe")
        .property(PropertyDescriptor::new("id",DataType::I64).id());
    let executor=SqlDataServiceExecutor::new(Dialect,Transport(state.clone()),Schema(Arc::new(entity)));
    let transaction=ready(executor.begin()).unwrap();
    let factory:Arc<dyn SqlStatementTelemetry>=Arc::new(Factory(state.clone()));
    let sink=state.clone();
    let observer:ExecutionObserver<'_>=Arc::new(move|metadata:ExecutionMetadata|{
        let fail={let mut state=sink.lock().unwrap();
            state.release_before_sink &= state.native_polls==0 || state.native_closed;
            let correlated=metadata.sql_log.telemetry.as_ref().and_then(|s|s.correlation.as_ref())
                .is_some_and(|s|s.trace_id=="buffer_trace" && s.span_id=="buffer_span");
            state.observations.push(json!({"count":metadata.result_count,
                "outcome":metadata.sql_log.execution_outcome.map(outcome),"correlated":correlated}));
            state.fault=="sink"};
        if fail {panic!("controlled observer fault");}
    });
    let entity=if input["known"].as_bool().unwrap(){"Probe"}else{"Missing"};
    let query=SelectQuery::new(entity).project("id").comment("Read buffered transaction rows")
        .purpose("Observe delivered rows and resource release");
    let request=QueryRequest{query,trace_chain:vec![],intent:teaql_core::QueryIntent::new(
        "Read buffered transaction rows","Observe delivered rows and resource release").unwrap(),
        capture_debug_query:false,capture_execution_metadata:input["capture"].as_bool().unwrap()};
    let open=||if input["observed"].as_bool().unwrap(){
        transaction.query_stream_observed(request,input["chunk"].as_u64().unwrap() as usize,observer)
    }else{transaction.query_stream(request,input["chunk"].as_u64().unwrap() as usize)};
    let configured=input["factory"].as_bool().unwrap();
    let mut stream=if configured{with_sql_statement_telemetry_scope(factory.clone(),open)}else{open()};
    let mut chunks=Vec::new();let mut values=Vec::new();let mut errors=0;
    let mut original_error=true;let mut compile_error=false;let mut pending=false;
    if input["consume"]!="unpolled" {
        for _ in 0..8 {
            let mut poll=||stream.next().now_or_never();
            let next=if configured{with_sql_statement_telemetry_scope(factory.clone(),poll)}else{poll()};
            match next {
                None=>{pending=true;break;},Some(None)=>break,
                Some(Some(Ok(chunk)))=>{
                    chunks.push(chunk.rows.len());
                    values.extend(chunk.rows.iter().map(|r|r.get("id").and_then(Value::try_i64).unwrap()));
                    if input["consume"]=="once"{break;}
                },
                Some(Some(Err(error)))=>{errors+=1;match error{
                    SqlExecutorError::Transport(error)=>original_error&=error.to_string()=="NATIVE_FAILURE",
                    SqlExecutorError::Compile(_)=>compile_error=true,
                    _=>original_error=false,
                };break;}
            }
        }
    }
    drop(stream);
    let state=state.lock().unwrap();
    json!({"provider_calls":state.provider_calls,"native_polls":state.native_polls,
        "native_closed":state.native_closed,"native_active":state.native_active,
        "scope_starts":state.scope_starts,"scope_finishes":state.scope_finishes,"scope_drops":state.scope_drops,
        "observations":state.observations,"release_before_finish":state.release_before_finish,
        "release_before_sink":state.release_before_sink,"active_after":state.active,
        "chunks":chunks,"values":values,"errors":errors,"original_error":original_error,
        "compile_error":compile_error,"pending":pending})
}
fn main(){
    std::panic::set_hook(Box::new(|_|{}));
    let input:Json=serde_json::from_str(&io::stdin().lock().lines().next().unwrap().unwrap()).unwrap();
    println!("TEAQL_PROBE_RESULT {}",observe(&input));
}
