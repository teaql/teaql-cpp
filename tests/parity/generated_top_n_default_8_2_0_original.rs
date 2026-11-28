//! Actual generated per-parent Top-N, trusted metadata and physical SQLite plans.
use domain::Q;
use serde_json::{Value as Json, json};
use std::ffi::{CStr, c_void};
use std::future::Future;
use std::sync::{Arc, Mutex};
use std::task::{Context, Poll, Waker};
use std::time::UNIX_EPOCH;

fn ready<F: Future>(future: F) -> F::Output {
    let mut future = std::pin::pin!(future);
    match future
        .as_mut()
        .poll(&mut Context::from_waker(Waker::noop()))
    {
        Poll::Ready(value) => value,
        Poll::Pending => panic!("The local Top-N fixture must complete synchronously"),
    }
}

struct SqlTrace {
    pool: Arc<Mutex<rusqlite::Connection>>,
    statements: Arc<Mutex<Vec<String>>>,
}

unsafe extern "C" fn record_statement(
    mask: u32,
    context: *mut c_void,
    statement: *mut c_void,
    _: *mut c_void,
) -> i32 {
    if mask == rusqlite::ffi::SQLITE_TRACE_STMT as u32 {
        let sql = unsafe { rusqlite::ffi::sqlite3_sql(statement.cast()) };
        if !sql.is_null() {
            let records = unsafe { &*context.cast::<Mutex<Vec<String>>>() };
            records
                .lock()
                .unwrap()
                .push(unsafe { CStr::from_ptr(sql) }.to_str().unwrap().to_owned());
        }
    }
    0
}

impl SqlTrace {
    fn install(pool: Arc<Mutex<rusqlite::Connection>>) -> Self {
        let statements = Arc::new(Mutex::new(Vec::<String>::new()));
        {
            let connection = pool.lock().unwrap();
            let result = unsafe {
                rusqlite::ffi::sqlite3_trace_v2(
                    connection.handle(),
                    rusqlite::ffi::SQLITE_TRACE_STMT as u32,
                    Some(record_statement),
                    Arc::as_ptr(&statements).cast_mut().cast(),
                )
            };
            if result != rusqlite::ffi::SQLITE_OK {
                panic!("Install actual SQLite statement tracing");
            }
        }
        Self { pool, statements }
    }

    fn records(&self) -> Vec<String> {
        self.statements.lock().unwrap().clone()
    }
}

impl Drop for SqlTrace {
    fn drop(&mut self) {
        let connection = self.pool.lock().unwrap();
        let result = unsafe {
            rusqlite::ffi::sqlite3_trace_v2(connection.handle(), 0, None, std::ptr::null_mut())
        };
        if result != rusqlite::ffi::SQLITE_OK {
            panic!("Remove fixture-owned SQLite statement tracing");
        }
    }
}

fn compact_list(rows: &teaql_core::SmartList<teaql_core::CompactRow>) -> Json {
    let mut value = list_metadata(rows);
    value["data"] = json!(
        rows.iter()
            .map(|row| row
                .iter()
                .map(|(key, value)| (key.clone(), format!("{value:?}")))
                .collect::<std::collections::BTreeMap<_, _>>())
            .collect::<Vec<_>>()
    );
    value
}

fn list_metadata<T>(rows: &teaql_core::SmartList<T>) -> Json {
    json!({"total_count":rows.total_count,"loaded":rows.is_loaded,
        "aggregations":rows.aggregations.iter().map(|(key,value)|
            (key.clone(),format!("{value:?}"))).collect::<std::collections::BTreeMap<_,_>>(),
        "summary":rows.summary.iter().map(|(key,value)|
            (key.clone(),format!("{value:?}"))).collect::<std::collections::BTreeMap<_,_>>(),
        "facets":rows.facets.iter().map(|(key,value)|
            (key.clone(),compact_list(value))).collect::<std::collections::BTreeMap<_,_>>()})
}

fn people(rows: &teaql_core::SmartList<domain::Person>) -> Json {
    let mut value = list_metadata(rows);
    value["data"] = json!(rows.iter().map(|person| {
        let handle = person.orders();
        let orders = handle.value().map(|rows| {
            let mut value = list_metadata(rows);
            value["data"] = json!(rows.iter().map(|order|json!({
                "id":order.id(),"version":order.version(),
                "priority_loaded":order.is_loaded("priority"),
                "priority":if order.is_loaded("priority") { json!(order.priority()) } else { Json::Null },
                "seller_loaded":order.is_loaded("seller"),
                "seller":order.seller().map(|seller|[seller.id() as i64,seller.version()]),
            })).collect::<Vec<_>>());
            value
        });
        json!({"id":person.id(),"version":person.version(),
            "name_loaded":person.is_loaded("name"),
            "name":if person.is_loaded("name") { json!(person.name()) } else { Json::Null },
            "orders_state":format!("{:?}",handle.state()),"orders":orders})
    }).collect::<Vec<_>>());
    value
}

fn observe(input: &Json) -> Json {
    let pool = Arc::new(Mutex::new(rusqlite::Connection::open_in_memory().unwrap()));
    pool.lock()
        .unwrap()
        .execute_batch(include_str!(env!("TEAQL_REQUEST_SCHEMA")))
        .unwrap();
    pool.lock()
        .unwrap()
        .execute_batch(include_str!(env!("TEAQL_REQUEST_ROWS")))
        .unwrap();
    let mut user_context = ready(domain::service_runtime_from_pool(pool.clone()))
        .unwrap()
        .with_active_root("Platform", 1);
    user_context.set_user_identifier("fixture");
    user_context.set_trace_id("generated_top_n");
    if input["logging"] == true {
        user_context.enable_all_sql_log();
    } else {
        user_context.disable_sql_log();
    }
    user_context.clear_sql_logs();
    let events = Arc::new(Mutex::new(Vec::<Json>::new()));
    let records = events.clone();
    let executor = user_context.require_resource::<domain::DataServiceExecutor>().unwrap().clone()
        .with_query_metadata_observer(Arc::new(move |metadata| {
            records.lock().unwrap().push(json!({"metadata":format!("{metadata:?}"),
                "started_nanos":u64::try_from(metadata.started_at.duration_since(UNIX_EPOCH).unwrap().as_nanos()).unwrap(),
                "ended_nanos":u64::try_from(metadata.ended_at.duration_since(UNIX_EPOCH).unwrap().as_nanos()).unwrap()}));
        }));
    user_context.insert_resource(executor);
    let minimal = input["minimal"].as_bool().unwrap();
    let mut child = if minimal {
        Q::orders_minimal()
    } else {
        Q::orders()
    }
    .order_by_priority_desc()
    .order_by_id_asc()
    .page_offset(
        input["child_offset"].as_u64().unwrap(),
        input["child_limit"].as_u64().unwrap(),
    );
    if let Some(threshold) = input["threshold"].as_u64() {
        child = child.top_n_probe_parent_threshold(threshold as usize);
    }
    if input["include_deleted"] == true {
        child = child.with_deleted_rows();
    }
    if input["nested"] == true {
        child = child.select_seller_with(if minimal {
            Q::companies_minimal()
        } else {
            Q::companies()
        });
    }
    macro_rules! modify {
        ($request:expr) => {{
            let mut request = $request
                .order_by_id_asc()
                .limit(input["parent_limit"].as_u64().unwrap());
            if input["include_deleted"] == true {
                request = request.with_deleted_rows();
            }
            if input["empty_parents"] == true {
                request = request.filter_with_json(r#"{"id":999}"#);
            }
            request.select_orders_with(child.clone())
        }};
    }
    let parent = if minimal {
        Q::people_minimal()
    } else {
        Q::people()
    };
    let request = if input["after_purpose"] == true {
        let staged = parent
            .comment("Inspect per-parent generated Top-N")
            .purpose("Qualify bounded probes and window relation loading");
        let purpose = staged.purpose;
        modify!(staged.inner).purpose(purpose)
    } else {
        modify!(parent)
            .comment("Inspect per-parent generated Top-N")
            .purpose("Qualify bounded probes and window relation loading")
    };
    let before = format!(
        "{:?}|{:?}|{:?}",
        request.inner.query(),
        request.inner.query_options(),
        teaql_core::request::QuerySelection::from(request.inner.clone())
    );
    let trace = SqlTrace::install(pool.clone());
    let mut output = json!({"result":null,"error":null});
    match ready(
        request
            .inner
            .clone()
            .purpose(request.purpose.clone())
            .execute_for_list(&user_context),
    ) {
        Ok(rows) => output["result"] = people(&rows),
        Err(error) => output["error"] = json!(error.to_string()),
    }
    output["physical_sql"] = json!(trace.records());
    drop(trace);
    let after = format!(
        "{:?}|{:?}|{:?}",
        request.inner.query(),
        request.inner.query_options(),
        teaql_core::request::QuerySelection::from(request.inner.clone())
    );
    output["source_unchanged"] = json!(before == after);
    output["events"] = json!(events.lock().unwrap().clone());
    output["logs"] = json!(
        user_context
            .sql_logs()
            .iter()
            .map(|entry| json!({"sql":entry.sql,
        "params":entry.params.iter().map(|value|format!("{value:?}")).collect::<Vec<_>>(),
        "operation":format!("{:?}",entry.operation),"comment":entry.comment,"purpose":entry.purpose,
        "audit_reason":entry.audit_reason,"debug_sql":entry.debug_sql,"pretty_sql":entry.pretty_sql,
        "context":format!("{:?}",entry.log_context),
        "trace":entry.trace_path.iter().map(|value|format!("{value:?}")).collect::<Vec<_>>(),
        "trace_chain":entry.trace_chain.iter().map(|value|format!("{value:?}")).collect::<Vec<_>>(),
        "result_count":entry.result_count,"result_type":entry.result_type,
        "affected_rows":entry.affected_rows,"summary":entry.result_summary}))
            .collect::<Vec<_>>()
    );
    output
}

fn main() {
    std::panic::set_hook(Box::new(|_| {}));
    let input = include_str!(env!("TEAQL_TOP_N_CASES"));
    let corpus: Json = serde_json::from_str(input).unwrap();
    let cases: Vec<_> = corpus["cases"]
        .as_array()
        .unwrap()
        .iter()
        .map(|case| {
            let value =
                std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| observe(&case["input"])))
                    .unwrap_or_else(|error| {
                        json!({"panic": if let Some(message) = error.downcast_ref::<String>() {
                message.clone()
            } else { error.downcast_ref::<&str>().unwrap().to_string() }})
                    });
            json!({"id":case["id"],"value":value})
        })
        .collect();
    println!("{}", json!({"input":input,"cases":cases}));
}
