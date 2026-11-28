//! Public runtime/provider observations for a scripted SQL-diagnostics capability.
use futures_util::{FutureExt, StreamExt};
use serde_json::{Value as Json, json};
use std::{collections::BTreeMap, io::{self, BufRead}, pin::Pin,
          sync::{Arc, Mutex}, task::{Context, Poll}};
use teaql_core::{CompactRow, DataType, EntityDescriptor, PropertyDescriptor, SelectQuery, Value};
use teaql_core::dynamic_fields::{DynamicFieldDefinitions, DynamicFieldError, DynamicFieldSelection};
use teaql_data_service::{DataServiceCapabilities, DataServiceExecutor, ExecutionObserver,
    MutationExecutor, MutationRequest, MutationResult, QueryExecutor, QueryRequest, QueryResult,
    QueryStream, SqlIntentRedactions, StreamChunk, StreamQueryExecutor};
use teaql_data_service::dynamic_fields::{DynamicFieldStore, DynamicFieldStreamPlan,
    DynamicFieldWrite, DynamicStorageFuture, DynamicStorageRows};
use teaql_runtime::dynamic_fields::DatabaseDynamicFieldsProvider;
use teaql_runtime::{InMemoryMetadataStore, PurposedSelectQuery,
    RuntimeAttributeValue, RuntimeOperation, RuntimeTelemetry, RuntimeTelemetryScope,
    SqlLogOptions, UserContext};

#[derive(Default)]
struct State {
    diagnostics: Vec<bool>, reads: usize, intent_classifications: usize,
    opens: usize, closes: usize, request_capture: bool, request_debug: bool,
    observer: bool, dynamic: bool, pending: bool,
}
struct Sdk(Arc<Mutex<State>>);
struct Scope;
impl RuntimeTelemetryScope for Scope {
    fn success(&mut self, _: BTreeMap<String, RuntimeAttributeValue>) {}
    fn failure(&mut self, _: &str) {}
}
impl RuntimeTelemetry for Sdk {
    fn is_noop(&self) -> bool { true }
    fn records_sql_diagnostics(&self) -> bool {
        let mut state = self.0.lock().unwrap();
        let index = state.reads;
        state.reads += 1;
        state.diagnostics[index.min(state.diagnostics.len()-1)]
    }
    fn start(&self, _: RuntimeOperation) -> Box<dyn RuntimeTelemetryScope> { Box::new(Scope) }
}
#[derive(Clone)]
struct Provider(Arc<Mutex<State>>);
impl DynamicFieldStore for Provider {
    fn is_transaction_bound(&self) -> bool { false }
    fn binding_key(&self) -> usize { 17 }
    fn source_identity(&self) -> Option<u64> { Some(23) }
    fn ensure_schema(&self) -> DynamicStorageFuture<'_, ()> { panic!("unexpected storage call") }
    fn load_values<'a>(&'a self, _: &'a str, _: &'a DynamicFieldDefinitions, _: &'a [u64],
        _: &'a DynamicFieldSelection, _: &'a teaql_core::QueryIntent)
        -> DynamicStorageFuture<'a, DynamicStorageRows> { panic!("unexpected storage load") }
    fn validate_writes(&self, _: &[DynamicFieldWrite]) -> Result<(), DynamicFieldError> {
        panic!("unexpected storage validation")
    }
    fn apply_writes<'a>(&'a self, _: &'a [DynamicFieldWrite], _: &'a teaql_core::MutationIntent)
        -> DynamicStorageFuture<'a, ()> { panic!("unexpected storage write") }
}
impl DataServiceExecutor for Provider {
    type Error = io::Error;
    fn capabilities(&self) -> DataServiceCapabilities { Default::default() }
}
impl QueryExecutor for Provider {
    fn dynamic_field_store(&self) -> Option<&dyn DynamicFieldStore> { Some(self) }
    fn query_log_intent(&self, _: &SelectQuery) -> SqlIntentRedactions {
        self.0.lock().unwrap().intent_classifications += 1;
        SqlIntentRedactions::default()
    }
    async fn query(&self, _: QueryRequest) -> Result<QueryResult, io::Error> {
        panic!("unexpected non-stream query")
    }
}
impl MutationExecutor for Provider {
    async fn mutate(&self, _: MutationRequest) -> Result<MutationResult, io::Error> {
        panic!("unexpected mutation")
    }
}
struct Cursor { state: Arc<Mutex<State>>, yielded: bool }
impl futures_core::Stream for Cursor {
    type Item = Result<StreamChunk, io::Error>;
    fn poll_next(mut self: Pin<&mut Self>, _: &mut Context<'_>) -> Poll<Option<Self::Item>> {
        if self.state.lock().unwrap().pending { return Poll::Pending; }
        if std::mem::replace(&mut self.yielded, true) { return Poll::Ready(None); }
        Poll::Ready(Some(Ok(StreamChunk { rows: vec![CompactRow::from_map(
            BTreeMap::from([("id".into(), Value::U64(1))]))], chunk_index: 0, is_last: true })))
    }
}
impl Drop for Cursor {
    fn drop(&mut self) { self.state.lock().unwrap().closes += 1; }
}
struct Retained<'a> { source: Cursor, _observer: Option<ExecutionObserver<'a>> }
impl futures_core::Stream for Retained<'_> {
    type Item = Result<StreamChunk, io::Error>;
    fn poll_next(mut self: Pin<&mut Self>, cx: &mut Context<'_>) -> Poll<Option<Self::Item>> {
        Pin::new(&mut self.source).poll_next(cx)
    }
}
impl Provider {
    fn open<'a>(&'a self, request: QueryRequest, dynamic: bool,
                observer: Option<ExecutionObserver<'a>>) -> QueryStream<'a, io::Error> {
        {
            let mut state = self.0.lock().unwrap();
            state.opens += 1; state.request_capture = request.capture_execution_metadata;
            state.request_debug = request.capture_debug_query;
            state.observer = observer.is_some(); state.dynamic = dynamic;
        }
        Box::pin(Retained { source: Cursor { state: self.0.clone(), yielded: false },
                            _observer: observer })
    }
}
impl StreamQueryExecutor for Provider {
    fn query_stream(&self, request: QueryRequest, _: usize) -> QueryStream<'_, io::Error> {
        self.open(request, false, None)
    }
    fn query_stream_observed<'a>(&'a self, request: QueryRequest, _: usize,
        observer: ExecutionObserver<'a>) -> QueryStream<'a, io::Error> {
        self.open(request, false, Some(observer))
    }
    fn query_stream_with_dynamic_fields<'a>(&'a self, request: QueryRequest, _: usize,
        plan: DynamicFieldStreamPlan, observer: Option<ExecutionObserver<'a>>)
        -> Result<QueryStream<'a, io::Error>, DynamicFieldError> {
        plan.validate_store(self)?;
        Ok(self.open(request, true, observer))
    }
}

async fn observe(input: &Json) -> Json {
    let state = Arc::new(Mutex::new(State { diagnostics: input["diagnostics"].as_array().unwrap()
        .iter().map(|v|v.as_bool().unwrap()).collect(), pending: input["consume"] == "pending",
        ..Default::default() }));
    let descriptor = EntityDescriptor::new("Probe")
        .property(PropertyDescriptor::new("id", DataType::U64).id());
    let mut user_context = UserContext::new()
        .with_metadata(InMemoryMetadataStore::new().with_entity(descriptor))
        .with_runtime_telemetry(Arc::new(Sdk(state.clone())));
    user_context.set_sql_log_options(SqlLogOptions { select: input["select"].as_bool().unwrap(),
                                                    mutation: false });
    user_context.insert_resource(Provider(state.clone()));
    let mut query = SelectQuery::new("Probe").comment("Observe stream capture")
        .purpose("Compare a saved capture decision").stream(1);
    if input["dynamic"].as_bool().unwrap() {
        let definitions = DynamicFieldDefinitions::new("Probe", "1", []).unwrap();
        let provider = DatabaseDynamicFieldsProvider::<Provider>::new("capture-probe", [definitions]).unwrap();
        user_context.set_dynamic_fields_provider(Arc::new(provider));
        query = query.select_dynamic_fields(DynamicFieldSelection::All);
    }
    let purposed = PurposedSelectQuery::new(query, "Compare a saved capture decision");
    let service = user_context.entity_data_service::<Provider>("Probe").unwrap();
    let mut stream = service.fetch_stream(&purposed).await.unwrap();
    let mut chunks = 0; let mut rows = 0; let mut pending = false;
    match input["consume"].as_str().unwrap() {
        "unpolled" => (),
        "pending" => pending = stream.next().now_or_never().is_none(),
        "one" => { let chunk = stream.next().await.unwrap().unwrap(); chunks += 1; rows += chunk.rows.len(); },
        "end" => while let Some(chunk) = stream.next().await { chunks += 1; rows += chunk.unwrap().rows.len(); },
        _ => panic!("invalid consumption fixture"),
    }
    drop(stream);
    let state = state.lock().unwrap();
    json!({"request_capture":state.request_capture,"request_debug":state.request_debug,
        "observer":state.observer,"sdk_reads":state.reads,"intent_classifications":state.intent_classifications,
        "opens":state.opens,"closes":state.closes,"dynamic":state.dynamic,
        "chunks":chunks,"rows":rows,"pending":pending})
}
#[tokio::main(flavor="current_thread")]
async fn main() {
    let input: Json = serde_json::from_str(&io::stdin().lock().lines().next().unwrap().unwrap()).unwrap();
    println!("TEAQL_PROBE_RESULT {}", observe(&input).await);
}
