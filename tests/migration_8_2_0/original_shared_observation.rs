//! Additive public-API observer; no runtime implementation is reproduced here.
use futures_util::{FutureExt, StreamExt};
use serde_json::{json, Value as Json};
use std::{collections::BTreeMap, future::Future, io::{self, Read},
    panic::AssertUnwindSafe, pin::Pin, sync::{Arc, Mutex}, task::{Context, Poll}};
use teaql_core::{CompactRow, DataType, EntityDescriptor, PropertyDescriptor, SelectQuery, SmartList, Value};
use teaql_data_service::{DataServiceCapabilities, DataServiceExecutor, ExecutionMetadata,
    MutationExecutor, MutationRequest, MutationResult, QueryExecutor, QueryRequest, QueryResult};
use teaql_runtime::{DataServiceError, InMemoryMetadataStore, PurposedSelectQuery,
    RuntimeAttributeValue, RuntimeOperation, RuntimeTelemetry, RuntimeTelemetryScope, SqlLogOptions, UserContext};

#[derive(Default)]
struct State {
    noop: bool, diagnostics: Vec<bool>, reads: usize, active: String,
    starts: Vec<Json>, terminals: Vec<Json>, drops: Vec<usize>,
    work_polls: Vec<String>, work_stops: Vec<String>,
    provider_calls: Vec<Json>, provider_polls: Vec<String>, provider_stops: Vec<String>,
}
type Shared = Arc<Mutex<State>>;
fn attrs(values: BTreeMap<String, RuntimeAttributeValue>) -> Json {
    Json::Object(values.into_iter().map(|(k,v)| (k, match v {
        RuntimeAttributeValue::String(v) => json!(v), RuntimeAttributeValue::Integer(v) => json!(v),
        RuntimeAttributeValue::Float(v) => json!(v), RuntimeAttributeValue::Boolean(v) => json!(v),
    })).collect())
}
struct Sdk { state: Shared, other: bool }
struct Scope { state: Shared, id: usize, name: String }
struct Restore { state: Shared, previous: String }
impl Drop for Restore {
    fn drop(&mut self) { self.state.lock().unwrap().active = std::mem::take(&mut self.previous); }
}
impl RuntimeTelemetry for Sdk {
    fn is_noop(&self) -> bool { !self.other && self.state.lock().unwrap().noop }
    fn records_sql_diagnostics(&self) -> bool {
        let mut s = self.state.lock().unwrap(); let i=s.reads; s.reads+=1;
        s.diagnostics[i.min(s.diagnostics.len()-1)]
    }
    fn start(&self, operation: RuntimeOperation) -> Box<dyn RuntimeTelemetryScope> {
        let mut s=self.state.lock().unwrap(); let id=s.starts.len(); let parent=s.active.clone();
        let name=operation.name.clone();
        s.starts.push(json!({"id":id,"family":operation.family,"name":name,
            "attributes":attrs(operation.attributes),"parent":parent}));
        Box::new(Scope { state:self.state.clone(), id, name })
    }
}
impl RuntimeTelemetryScope for Scope {
    fn with_context(&self, callback: &mut dyn FnMut()) {
        let previous=std::mem::replace(&mut self.state.lock().unwrap().active,self.name.clone());
        let _restore=Restore { state:self.state.clone(),previous }; callback();
    }
    fn success(&mut self, values: BTreeMap<String,RuntimeAttributeValue>) {
        self.state.lock().unwrap().terminals.push(json!({"id":self.id,"error":null,"attributes":attrs(values)}));
    }
    fn failure(&mut self, error: &str) { self.failure_with_attributes(error,BTreeMap::new()); }
    fn failure_with_attributes(&mut self,error: &str,values: BTreeMap<String,RuntimeAttributeValue>) {
        self.state.lock().unwrap().terminals.push(json!({"id":self.id,"error":error,"attributes":attrs(values)}));
    }
}
impl Drop for Scope { fn drop(&mut self) { self.state.lock().unwrap().drops.push(self.id); } }

#[derive(Clone)]
struct Provider { state: Shared, pause: bool, outcome: String }
impl DataServiceExecutor for Provider {
    type Error=io::Error;
    fn capabilities(&self)->DataServiceCapabilities { Default::default() }
}
struct QueryWork { state:Shared,pause:bool,outcome:String }
impl Future for QueryWork {
    type Output=Result<QueryResult,io::Error>;
    fn poll(mut self:Pin<&mut Self>,cx:&mut Context<'_>)->Poll<Self::Output> {
        { let mut s=self.state.lock().unwrap(); let active=s.active.clone(); s.provider_polls.push(active); }
        if std::mem::take(&mut self.pause) { cx.waker().wake_by_ref(); return Poll::Pending; }
        if self.outcome=="panic" { std::panic::panic_any(71_u32); }
        if self.outcome=="error" { return Poll::Ready(Err(io::Error::other("PRIVATE-OBSERVATION-ERROR"))); }
        Poll::Ready(Ok(QueryResult {rows:(1..=2).map(|id|CompactRow::from_map(
            BTreeMap::from([("id".into(),Value::U64(id))]))).collect(),metadata:ExecutionMetadata::unrecorded_query(2)}))
    }
}
impl Drop for QueryWork {
    fn drop(&mut self) { let mut s=self.state.lock().unwrap();let active=s.active.clone();s.provider_stops.push(active); }
}
impl QueryExecutor for Provider {
    async fn query(&self,request:QueryRequest)->Result<QueryResult,io::Error> {
        { let mut s=self.state.lock().unwrap();let active=s.active.clone();s.provider_calls.push(json!({
            "active":active,"capture":request.capture_execution_metadata,"debug":request.capture_debug_query})); }
        QueryWork {state:self.state.clone(),pause:self.pause,outcome:self.outcome.clone()}.await
    }
}
impl MutationExecutor for Provider {
    async fn mutate(&self,_:MutationRequest)->Result<MutationResult,io::Error> { panic!("Unexpected mutation") }
}
fn query()->PurposedSelectQuery {
    PurposedSelectQuery::new(SelectQuery::new("Probe").comment("Observe public request")
        .purpose("Compare logical execution ownership"),"Compare logical execution ownership")
}
async fn request(context:&UserContext)->Result<Vec<CompactRow>,DataServiceError<io::Error>> {
    context.entity_data_service::<Provider>("Probe").unwrap().fetch_all_owned(query()).await
}
struct Body<F> { source:Pin<Box<F>>,state:Shared,pause:bool }
impl<F:Future> Future for Body<F> {
    type Output=F::Output;
    fn poll(mut self:Pin<&mut Self>,cx:&mut Context<'_>)->Poll<Self::Output> {
        { let mut s=self.state.lock().unwrap();let active=s.active.clone();s.work_polls.push(active); }
        if std::mem::take(&mut self.pause) { cx.waker().wake_by_ref();return Poll::Pending; }
        self.source.as_mut().poll(cx)
    }
}
impl<F> Drop for Body<F> {
    fn drop(&mut self) { let mut s=self.state.lock().unwrap();let active=s.active.clone();s.work_stops.push(active); }
}
struct Cursor<'a> {state:Shared,context:&'a UserContext,other:&'a UserContext,
    nested:String,outcome:String,pause:bool,index:u64}
impl futures_core::Stream for Cursor<'_> {
    type Item=Result<u64,io::Error>;
    fn poll_next(mut self:Pin<&mut Self>,cx:&mut Context<'_>)->Poll<Option<Self::Item>> {
        { let mut s=self.state.lock().unwrap();let active=s.active.clone();s.work_polls.push(active); }
        if std::mem::take(&mut self.pause) {cx.waker().wake_by_ref();return Poll::Pending;}
        if self.index==0 && self.nested!="none" {
            let context=if self.nested=="other" {self.other} else {self.context};
            let mut child=Box::pin(request(context));
            if !matches!(child.as_mut().poll(cx),Poll::Ready(Ok(_))) { panic!("Nested fixture must complete"); }
        }
        self.index+=1;
        if self.index==2 && self.outcome=="panic" { std::panic::panic_any(71_u32); }
        if self.index==2 && self.outcome=="error" { return Poll::Ready(Some(Err(io::Error::other("PRIVATE-OBSERVATION-ERROR")))); }
        Poll::Ready((self.index<=2).then_some(Ok(self.index)))
    }
}
impl Drop for Cursor<'_> {
    fn drop(&mut self) {let mut s=self.state.lock().unwrap();let active=s.active.clone();s.work_stops.push(active);}
}
fn build_context(state:&Shared,other:bool,pause:bool,outcome:&str)->UserContext {
    let mut context=UserContext::new().with_metadata(InMemoryMetadataStore::new().with_entity(
        EntityDescriptor::new("Probe").property(PropertyDescriptor::new("id",DataType::U64).id())))
        .with_runtime_telemetry(Arc::new(Sdk {state:state.clone(),other}));
    context.set_sql_log_options(SqlLogOptions { select:false,mutation:false });
    context.insert_resource(Provider {state:state.clone(),pause,outcome:outcome.into()}); context
}

#[tokio::main(flavor="current_thread")]
async fn main() {
    std::panic::set_hook(Box::new(|_| {}));
    let mut text=String::new();io::stdin().read_to_string(&mut text).unwrap();
    let input:Json=serde_json::from_str(&text).unwrap();
    let kind=input["kind"].as_str().unwrap();let consume=input["consume"].as_str().unwrap();
    let outcome=input["outcome"].as_str().unwrap();let pause=input["pause"].as_bool().unwrap();
    let nested=input["nested"].as_str().unwrap();
    let state=Arc::new(Mutex::new(State {noop:input["noop"].as_bool().unwrap(),
        diagnostics:input["diagnostics"].as_array().unwrap().iter().map(|v|v.as_bool().unwrap()).collect(),..Default::default()}));
    let context=build_context(&state,false,kind=="request" && pause,if kind=="request" {outcome} else {"success"});
    let other=build_context(&state,true,false,"success");
    let flip=|| {if input["flip"].as_bool().unwrap() {let mut s=state.lock().unwrap();s.noop=!s.noop;}};
    let mut values=Vec::new();let mut returned_error=false;let mut panic=false;let mut pending=false;
    let mut restored=true;let before;
    if kind=="stream" {
        let source=Box::pin(Cursor {state:state.clone(),context:&context,other:&other,nested:nested.into(),
            outcome:outcome.into(),pause,index:0});
        let mut stream=context.observe_generated_stream("Probe",source);
        before={let s=state.lock().unwrap();json!({"starts":s.starts.len(),"diagnostics_reads":s.reads})};
        flip();
        if consume!="unpolled" {
            loop {
                let next=AssertUnwindSafe(stream.next()).catch_unwind().now_or_never();
                restored &= state.lock().unwrap().active.is_empty();
                match next {
                    None=>{pending=true;if consume=="cancel_pending" {break;}},
                    Some(Err(payload))=>{panic=payload.downcast_ref::<u32>()==Some(&71);break;},
                    Some(Ok(None))=>break,
                    Some(Ok(Some(Err(error))))=>{returned_error=error.to_string()=="PRIVATE-OBSERVATION-ERROR";break;},
                    Some(Ok(Some(Ok(value))))=>{values.push(value);if consume=="one" {break;}},
                }
            }
        }
        drop(stream);
    } else {
        let service=context.entity_data_service::<Provider>("Probe").unwrap();
        let prebuilt=service.fetch_all_owned(query());
        let list=async {
            if nested=="same" { request(&context).await.unwrap(); }
            if nested=="other" { request(&other).await.unwrap(); }
            if nested=="prebuilt" { prebuilt.await.unwrap(); }
            if outcome=="panic" {std::panic::panic_any(71_u32);}
            if outcome=="error" {return Err(io::Error::other("PRIVATE-OBSERVATION-ERROR"));}
            Ok(SmartList::new(vec![1_u64,2]).with_total_count(1000))
        };
        let mut future:Pin<Box<dyn Future<Output=Result<Vec<u64>,String>>+'_>>=if kind=="list" {
            let observed=context.observe_generated_list("Probe",Body {source:Box::pin(list),state:state.clone(),pause});
            Box::pin(async {observed.await.map(|v|v.data).map_err(|e|e.to_string())})
        } else {
            Box::pin(async {request(&context).await.map(|rows|rows.into_iter().map(|r|match r.get("id") {
                Some(Value::U64(v))=>*v,_=>panic!("Original row identity missing")}).collect())
                .map_err(|e|match e {DataServiceError::Executor(e)=>e.to_string(),_=>panic!("Unexpected error kind")})})
        };
        before={let s=state.lock().unwrap();json!({"starts":s.starts.len(),"diagnostics_reads":s.reads})};
        flip();
        if consume!="unpolled" {
            loop {
                let next=AssertUnwindSafe(future.as_mut()).catch_unwind().now_or_never();
                restored &= state.lock().unwrap().active.is_empty();
                match next {
                    None=>{pending=true;if consume=="cancel_pending" {break;}},
                    Some(Err(payload))=>{panic=payload.downcast_ref::<u32>()==Some(&71);break;},
                    Some(Ok(Ok(rows)))=>{values=rows;break;},
                    Some(Ok(Err(error)))=>{returned_error=error=="PRIVATE-OBSERVATION-ERROR";break;},
                }
            }
        }
        drop(future);
    }
    drop(other);drop(context);
    let s=state.lock().unwrap();
    println!("TEAQL_PROBE_RESULT {}",json!({"before":before,"values":values,"returned_error":returned_error,
        "panic":panic,"pending":pending,"restored":restored,"active_after":s.active,
        "diagnostics_reads":s.reads,"starts":s.starts,"terminals":s.terminals,"drops":s.drops,
        "work_polls":s.work_polls,"work_stops":s.work_stops,"provider_calls":s.provider_calls,
        "provider_polls":s.provider_polls,"provider_stops":s.provider_stops}));
}
