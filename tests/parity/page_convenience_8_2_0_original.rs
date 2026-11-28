//! Original current list/count composition defining the C++ page convenience.
use domain::Q;
use serde_json::{json, Value as Json};
use std::future::Future;
use std::sync::{Arc, Mutex};
use std::task::{Context, Poll, Waker};

fn ready<F: Future>(future: F) -> F::Output {
    let mut future = std::pin::pin!(future);
    match future.as_mut().poll(&mut Context::from_waker(Waker::noop())) {
        Poll::Ready(value) => value,
        Poll::Pending => panic!("The local in-memory stores must complete synchronously"),
    }
}

fn compact_list(rows: &teaql_core::SmartList<teaql_core::CompactRow>) -> Json {
    json!({"data":rows.iter().map(|row|row.iter().map(|(key,value)|
        (key.clone(),format!("{value:?}"))).collect::<std::collections::BTreeMap<_,_>>()).collect::<Vec<_>>(),
        "total_count":rows.total_count,"loaded":rows.is_loaded,
        "aggregations":rows.aggregations.iter().map(|(key,value)|
            (key.clone(),format!("{value:?}"))).collect::<std::collections::BTreeMap<_,_>>(),
        "summary":rows.summary.iter().map(|(key,value)|
            (key.clone(),format!("{value:?}"))).collect::<std::collections::BTreeMap<_,_>>(),
        "facets":rows.facets.iter().map(|(key,value)|
            (key.clone(),compact_list(value))).collect::<std::collections::BTreeMap<_,_>>()})
}

fn observe(input: &Json) -> Json {
    let pool = Arc::new(Mutex::new(rusqlite::Connection::open_in_memory().unwrap()));
    pool.lock().unwrap().execute_batch(include_str!(env!("TEAQL_REQUEST_SCHEMA"))).unwrap();
    pool.lock().unwrap().execute_batch(include_str!(env!("TEAQL_REQUEST_ROWS"))).unwrap();
    let mut user_context = ready(domain::service_runtime_from_pool(pool.clone())).unwrap()
        .with_active_root("Platform", 1);
    user_context.set_user_identifier("fixture");
    user_context.set_trace_id("request_execution");
    user_context.set_continuous_page_cursor_store(Arc::new(
        teaql_runtime::InMemoryContinuousPageCursorStore::default()));
    user_context.set_id_set_store(Arc::new(teaql_runtime::InMemoryIdSetStore::default()));
    if input["missing_table"] == true {
        let table = match input["entity"].as_str().unwrap() {
            "person" => "person_data", "product" => "product_data",
            "line" => "line_data", "order" => "order_data", _ => unreachable!(),
        };
        pool.lock().unwrap().execute_batch(&format!(
            "ALTER TABLE {table} RENAME TO hidden_{table}")).unwrap();
    }
    macro_rules! pagination {
        ($request:expr) => {{
            let mut request = $request;
            for operation in input["pagination"].as_array().unwrap() {
                let number = operation["number"].as_u64().unwrap();
                let size = operation["size"].as_u64().unwrap();
                request = match operation["op"].as_str().unwrap() {
                    "limit" => request.limit(size), "skip" => request.skip(number),
                    "offset_only" => request.offset_only(number),
                    "offset" => request.offset(number, size),
                    "page_offset" => request.page_offset(number, size),
                    "offset_size" => request.offset_size(number, size),
                    "top" => request.top(size), "page_number" => request.page_number(number, size),
                    "page_number_default" => request.page_number_default(number),
                    "page" => request.page(number, size), "page_default" => request.page_default(number),
                    "unlimited" => request.unlimited(), _ => unreachable!(),
                };
            }
            request
        }};
    }
    macro_rules! execute {
        ($query:expr) => {{
            let mut request = $query;
            for filter in input["filters"].as_array().unwrap() {
                request = request.filter_with_json(filter.as_str().unwrap());
            }
            request = match input["optimization"].as_str().unwrap() {
                "id_set" => request.optimize_pagination_with_id_set_config(
                    "execution_fixture", 60, input["max_ids"].as_u64().unwrap()),
                "continuous" => request.optimize_for_continuous_page_fetch_with("execution_fixture", 60),
                "none" => request, _ => unreachable!(),
            };
            request = match input["count"].as_str().unwrap_or("none") {
                "none" => request, "count" => request.count(),
                "named" => request.count_as("business_total"),
                "aggregate" => request.aggregate_count("stat_total"), _ => unreachable!(),
            };
            let request = if input["after_purpose"] == true {
                let staged = request.comment("inspect generated execution")
                    .purpose("qualify generated execution");
                let purpose = staged.purpose;
                pagination!(staged.inner).purpose(purpose)
            } else {
                pagination!(request).comment("inspect generated execution")
                    .purpose("qualify generated execution")
            };
            let before = format!("{:?}|{:?}|{:?}", request.inner.query(),
                request.inner.query_options(),
                teaql_core::request::QuerySelection::from(request.inner.clone()));
            let inner = if request.inner.query_options().page_count_operation.is_some() {
                request.inner.clone()
            } else { request.inner.clone().count() };
            let executable = inner.page_offset(input["offset"].as_u64().unwrap(),
                input["limit"].as_u64().unwrap()).purpose(request.purpose.clone());
            let mut out = json!({"value":null,"total_count":null,"aggregations":{},
                "summary":{},"facets":{},"loaded":null,"error":null});
            match ready(executable.execute_for_list(&user_context)) {
                Ok(rows) => {
                    out["total_count"] = json!(rows.total_count);
                    out["loaded"] = json!(rows.is_loaded);
                    out["aggregations"] = json!(rows.aggregations.iter().map(|(key,value)|
                        (key.clone(),format!("{value:?}"))).collect::<std::collections::BTreeMap<_,_>>());
                    out["summary"] = json!(rows.summary.iter().map(|(key,value)|
                        (key.clone(),format!("{value:?}"))).collect::<std::collections::BTreeMap<_,_>>());
                    out["facets"] = json!(rows.facets.iter().map(|(key,value)|
                        (key.clone(),compact_list(value))).collect::<std::collections::BTreeMap<_,_>>());
                    out["value"] = json!(rows.into_iter().map(|entity|
                        [entity.id() as i64,entity.version()]).collect::<Vec<_>>());
                },
                Err(error) => out["error"] = json!(error.to_string()),
            }
            let after = format!("{:?}|{:?}|{:?}", request.inner.query(),
                request.inner.query_options(),
                teaql_core::request::QuerySelection::from(request.inner.clone()));
            out["source_unchanged"] = json!(before == after);
            out
        }};
    }
    let mut runs = Vec::new();
    for _ in 0..input["rounds"].as_u64().unwrap_or(1) {
        let minimal = input["minimal"].as_bool().unwrap();
        runs.push(match input["entity"].as_str().unwrap() {
            "person" => execute!(if minimal { Q::people_minimal() } else { Q::people() }),
            "product" => execute!(if minimal { Q::products_minimal() } else { Q::products() }),
            "order" => execute!(if minimal { Q::orders_minimal() } else { Q::orders() }),
            "line" => execute!(if minimal { Q::lines_minimal() } else { Q::lines() }),
            _ => unreachable!(),
        });
    }
    let logs = user_context.sql_logs().iter().map(|entry|json!({"sql":entry.sql,
        "params":entry.params.iter().map(|v|format!("{v:?}")).collect::<Vec<_>>(),
        "operation":format!("{:?}",entry.operation),"comment":entry.comment,"purpose":entry.purpose,
        "audit_reason":entry.audit_reason,"debug_sql":entry.debug_sql,"pretty_sql":entry.pretty_sql,
        "context":format!("{:?}",entry.log_context),
        "trace":entry.trace_path.iter().map(|v|format!("{v:?}")).collect::<Vec<_>>(),
        "trace_chain":entry.trace_chain.iter().map(|v|format!("{v:?}")).collect::<Vec<_>>(),
        "result_count":entry.result_count,"result_type":entry.result_type,
        "affected_rows":entry.affected_rows,"summary":entry.result_summary})).collect::<Vec<_>>();
    json!({"runs": runs, "logs": logs})
}

fn main() {
    std::panic::set_hook(Box::new(|_| {}));
    let input = include_str!(env!("TEAQL_REQUEST_CASES"));
    let corpus: Json = serde_json::from_str(input).unwrap();
    let cases: Vec<_> = corpus["cases"].as_array().unwrap().iter().map(|case| {
        let value = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| observe(&case["input"])))
            .unwrap_or_else(|error| json!({"panic": if let Some(message) = error.downcast_ref::<String>() {
                message.clone()
            } else { error.downcast_ref::<&str>().unwrap().to_string() }}));
        json!({"id":case["id"],"family":case["family"],"value":value})
    }).collect();
    println!("{}",json!({"input":input,"cases":cases}));
}
