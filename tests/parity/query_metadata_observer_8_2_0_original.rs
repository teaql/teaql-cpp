//! Actual generated trusted metadata callbacks, independent from safe SQL logs.
use serde_json::{json, Value as Json};
use std::future::Future;
use std::sync::{Arc, Mutex};
use std::task::{Context, Poll, Waker};
use std::time::UNIX_EPOCH;

fn ready<F: Future>(future: F) -> F::Output {
    let mut future = std::pin::pin!(future);
    match future.as_mut().poll(&mut Context::from_waker(Waker::noop())) {
        Poll::Ready(value) => value,
        Poll::Pending => panic!("The local SQLite observer fixture must complete synchronously"),
    }
}

fn observe(input: &Json) -> Json {
    let mut user_context = ready(domain::service_runtime(domain::ServiceRuntimeConfig {
        database_url: ":memory:".into(),
    })).unwrap();
    ready(user_context.ensure_schema()).unwrap();
    let pool = user_context.require_resource::<domain::DataServiceMutationExecutor>().unwrap()
        .connection().clone();
    pool.lock().unwrap().execute_batch(
        "INSERT OR IGNORE INTO platform_data(id,name,version) VALUES(1,'fixture',1);\
         INSERT INTO school_data(id,platform,name,rank,optional_rank,payload,advisor,version)\
         VALUES(11,1,'private school',1,NULL,NULL,NULL,1),\
         (12,1,'private school',2,NULL,NULL,NULL,1);"
    ).unwrap();
    user_context.set_trace_id("metadata_observer");
    user_context.set_user_identifier("fixture");
    if input["logging"] == true { user_context.enable_all_sql_log(); }
    else { user_context.disable_sql_log(); }
    user_context.clear_sql_logs();
    if input["population"] == "missing" {
        pool.lock().unwrap().execute_batch("ALTER TABLE school_data RENAME TO hidden_school_data").unwrap();
    }
    let events = Arc::new(Mutex::new(Vec::<Json>::new()));
    let original = user_context.require_resource::<domain::DataServiceExecutor>().unwrap().clone();
    let executor = if input["callback"] == "none" { original } else {
        let records = events.clone();
        let panics = input["callback"] == "panic";
        let first = original.with_query_metadata_observer(Arc::new(move |metadata| {
            records.lock().unwrap().push(json!({"callback":"first", "metadata":format!("{metadata:?}"),
                "started_nanos":u64::try_from(metadata.started_at.duration_since(UNIX_EPOCH).unwrap().as_nanos()).unwrap(),
                "ended_nanos":u64::try_from(metadata.ended_at.duration_since(UNIX_EPOCH).unwrap().as_nanos()).unwrap()}));
            if panics { panic!("first metadata callback failure"); }
        }));
        if input["second_clone"] == true {
            let records = events.clone();
            first.with_query_metadata_observer(Arc::new(move |metadata| {
                records.lock().unwrap().push(json!({"callback":"second", "metadata":format!("{metadata:?}"),
                    "started_nanos":u64::try_from(metadata.started_at.duration_since(UNIX_EPOCH).unwrap().as_nanos()).unwrap(),
                    "ended_nanos":u64::try_from(metadata.ended_at.duration_since(UNIX_EPOCH).unwrap().as_nanos()).unwrap()}));
                if panics { panic!("second metadata callback failure"); }
            }))
        } else { first }
    };
    user_context.insert_resource(executor);
    let mut query = domain::Q::schools()
        .filter_with_json(r#"{"name":"private school"}"#).order_by_id_asc().stream(1);
    if input["population"] == "empty" {
        query = query.filter_with_json(r#"{"id":999}"#);
    }
    let request = query.comment("Inspect provider metadata callbacks")
        .purpose("Qualify trusted observation separately from operator diagnostics");
    let mut output = json!({"rows":[],"count":null,"error":null});
    match input["mode"].as_str().unwrap() {
        "count" => match ready(request.execute_for_count(&user_context)) {
            Ok(value) => output["count"] = json!(value),
            Err(error) => output["error"] = json!(error.to_string()),
        },
        "list" => match ready(request.execute_for_list(&user_context)) {
            Ok(rows) => output["rows"] = json!(rows.iter().map(|row|[row.id(),row.version() as u64]).collect::<Vec<_>>()),
            Err(error) => output["error"] = json!(error.to_string()),
        },
        mode => match ready(request.execute_for_stream(&user_context)) {
            Ok(mut stream) => {
                let mut rows = Vec::new();
                loop {
                    let item = ready(std::future::poll_fn(|context|stream.as_mut().poll_next(context)));
                    match item {
                        Some(Ok(row)) => rows.push([row.id(),row.version() as u64]),
                        Some(Err(error)) => { output["error"] = json!(error.to_string()); break; },
                        None => break,
                    }
                    if mode == "stream_one" { break; }
                }
                drop(stream);
                output["rows"] = json!(rows);
            },
            Err(error) => output["error"] = json!(error.to_string()),
        },
    }
    output["events"] = json!(events.lock().unwrap().clone());
    output["logs"] = json!(user_context.sql_logs().iter().map(|entry|json!({"sql":entry.sql,
        "params":entry.params.iter().map(|value|format!("{value:?}")).collect::<Vec<_>>(),
        "operation":format!("{:?}",entry.operation),"comment":entry.comment,"purpose":entry.purpose,
        "audit_reason":entry.audit_reason,"debug_sql":entry.debug_sql,"pretty_sql":entry.pretty_sql,
        "context":format!("{:?}",entry.log_context),
        "trace":entry.trace_path.iter().map(|value|format!("{value:?}")).collect::<Vec<_>>(),
        "trace_chain":entry.trace_chain.iter().map(|value|format!("{value:?}")).collect::<Vec<_>>(),
        "result_count":entry.result_count,"result_type":entry.result_type,
        "affected_rows":entry.affected_rows,"summary":entry.result_summary})).collect::<Vec<_>>());
    output
}

fn main() {
    std::panic::set_hook(Box::new(|_| {}));
    let input = include_str!(env!("TEAQL_METADATA_OBSERVER_CASES"));
    let corpus: Json = serde_json::from_str(input).unwrap();
    let cases: Vec<_> = corpus["cases"].as_array().unwrap().iter().map(|case| {
        let value = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| observe(&case["input"])))
            .unwrap_or_else(|error| json!({"panic": if let Some(message) = error.downcast_ref::<String>() {
                message.clone()
            } else { error.downcast_ref::<&str>().unwrap().to_string() }}));
        json!({"id":case["id"],"value":value})
    }).collect();
    println!("{}",json!({"input":input,"cases":cases}));
}
