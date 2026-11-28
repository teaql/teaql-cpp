//! Execute every current configured-type sample input through its real module factory.
extern crate rusqlite;
extern crate teaql_provider_sqlite;
use teaql_provider_sqlite::SqliteProviderExt;
use serde_json::{json, Value as Json};
use std::{future::Future, sync::{Arc,Mutex}, task::{Context,Poll,Waker}};

fn ready<F: Future>(future: F) -> F::Output {
    let mut future=std::pin::pin!(future);
    match future.as_mut().poll(&mut Context::from_waker(Waker::noop())) {
        Poll::Ready(value)=>value,
        Poll::Pending=>panic!("The configured-type SQLite fixture must complete synchronously"),
    }
}

fn snapshot(connection: &rusqlite::Connection) -> Json {
    let mut out=serde_json::Map::new();
    for table in ["platform_data","priority_data","sample_item_data"] {
        let present:bool=connection.query_row("SELECT EXISTS(SELECT 1 FROM sqlite_master WHERE type='table' AND name=?)",[table],|row|row.get(0)).unwrap();
        let mut values=Vec::new();
        if present {
            let mut statement=connection.prepare(&format!("SELECT * FROM {table} ORDER BY id")).unwrap();
            let columns:Vec<_>=statement.column_names().into_iter().map(str::to_owned).collect();
            let mut cursor=statement.query([]).unwrap();
            while let Some(row)=cursor.next().unwrap() {
                let mut value=serde_json::Map::new();
                for (index,column) in columns.iter().enumerate() {
                    let cell=match row.get_ref(index).unwrap() {
                        rusqlite::types::ValueRef::Null=>Json::Null,
                        rusqlite::types::ValueRef::Integer(value)=>json!(value),
                        rusqlite::types::ValueRef::Real(value)=>json!(value),
                        rusqlite::types::ValueRef::Text(value)=>json!(std::str::from_utf8(value).unwrap()),
                        rusqlite::types::ValueRef::Blob(_)=>panic!("Unexpected configured-type sample blob"),
                    };
                    value.insert(column.clone(),cell);
                }
                values.push(Json::Object(value));
            }
        }
        out.insert(table.into(),json!({"present":present,"rows":values}));
    }
    out.insert("autocommit".into(),json!(connection.is_autocommit()));
    Json::Object(out)
}

fn observe(case: &Json) -> Json {
    let input=&case["input"];
    let pool=Arc::new(Mutex::new(rusqlite::Connection::open_in_memory().unwrap()));
    let module=match input["module"].as_str().unwrap() {
        "plain"=>domain::module(),
        "checker"=>domain::module_with_checkers(),
        "behavior"=>domain::module_with_behaviors(),
        "combined"=>domain::module_with_behaviors_and_checkers(),
        _=>panic!("Unknown configured-type module factory"),
    };
    let mut user_context=module.into_context();
    user_context.disable_sql_log();
    let transport=domain::DataServiceMutationExecutor::new(pool.clone());
    user_context.set_internal_id_generator(domain::DataServiceIdGenerator::from_executor(transport.clone()));
    user_context.use_sqlite_provider(transport.clone());
    user_context.set_business_clock(teaql_runtime::FixedBusinessClock::new(
        teaql_core::time::Timestamp(1_700_000_000_000).to_datetime()));
    let executor=domain::ServiceRuntimeExecutor::new(transport);
    user_context.register_executor(executor.clone());
    user_context.insert_resource(executor);
    let schema=ready(user_context.ensure_schema());
    let schema_stored=snapshot(&pool.lock().unwrap());
    if let Err(error)=schema {
        return json!({"id":case["id"],"value":{"schema_error":error.to_string(),"schema_stored":schema_stored,"rounds":[]}});
    }
    {
        let connection=pool.lock().unwrap();
        if input["root"]=="missing" {
            connection.execute_batch("PRAGMA foreign_keys=OFF; DELETE FROM platform_data; PRAGMA foreign_keys=ON;").unwrap();
        }
        if input["fault"]==true {
            connection.execute_batch("CREATE TRIGGER sample_failure BEFORE INSERT ON sample_item_data WHEN NEW.id=3 BEGIN SELECT RAISE(ABORT,'sample type fixture failed'); END;").unwrap();
        }
    }
    user_context.enable_all_sql_log();
    let mut rounds=Vec::new();
    for _ in 0..input["rounds"].as_u64().unwrap() {
        user_context.clear_sql_logs();
        let before=snapshot(&pool.lock().unwrap());
        let scale=match input["scale"].as_str().unwrap() {
            "Tiny"=>domain::SampleDataScale::Tiny,
            "Small"=>domain::SampleDataScale::Small,
            _=>panic!("Unknown configured-type sample scale"),
        };
        let report=match ready(domain::generate_sample_data(&user_context,
            domain::SampleDataPlan {scale,seed:input["seed"].as_u64().unwrap()})) {
            Ok(report)=>json!({"generated":report.generated,"error":null,
                "skipped":report.skipped.iter().map(|skip|json!({"entity":skip.entity,"reason":skip.reason})).collect::<Vec<_>>()}),
            Err(error)=>json!({"error":error.to_string()}),
        };
        let logs:Vec<_>=user_context.sql_logs().iter().map(|entry|json!({
            "context":format!("{:?}",entry.log_context),"operation":format!("{:?}",entry.operation),
            "sql":entry.sql,"params":entry.params.iter().map(|value|format!("{value:?}")).collect::<Vec<_>>(),
            "comment":entry.comment,"purpose":entry.purpose,"audit_reason":entry.audit_reason,
            "trace":format!("{:?}",entry.trace_path),"trace_chain":format!("{:?}",entry.trace_chain),
            "debug_sql":entry.debug_sql,"pretty_sql":entry.pretty_sql,
            "result_count":entry.result_count,"result_type":entry.result_type,
            "affected_rows":entry.affected_rows,"summary":entry.result_summary,
        })).collect();
        rounds.push(json!({"before":before,"report":report,"after":snapshot(&pool.lock().unwrap()),"logs":logs}));
    }
    json!({"id":case["id"],"value":{"schema_error":null,"schema_stored":schema_stored,"rounds":rounds}})
}

fn main() {
    let input=include_str!(env!("TEAQL_GENERATED_SAMPLE_TYPES_CASES"));
    let corpus:Json=serde_json::from_str(input).unwrap();
    let kind=env!("TEAQL_SAMPLE_TYPES_KIND");
    let cases:Vec<_>=corpus["cases"].as_array().unwrap().iter()
        .filter(|case|case["input"]["case"]==kind).map(observe).collect();
    println!("{}",json!({"input":input,"kind":kind,"cases":cases}));
}
