//! Run the unchanged generated sample-data entry over real SQLite.
extern crate rusqlite;
extern crate teaql_provider_sqlite;
use domain::{SampleDataPlan, SampleDataScale};
use serde_json::{Value, json};
use std::{
    future::Future,
    io::{self, BufRead},
    sync::{Arc, Mutex},
    task::{Context, Poll, Wake, Waker},
};
struct NoWake;
impl Wake for NoWake {
    fn wake(self: Arc<Self>) {}
}
fn wait<T>(future: impl Future<Output = T>) -> T {
    let mut future = Box::pin(future);
    let waker = Waker::from(Arc::new(NoWake));
    let mut context = Context::from_waker(&waker);
    loop {
        if let Poll::Ready(result) = future.as_mut().poll(&mut context) {
            return result;
        }
    }
}
fn physical(pool:&Arc<Mutex<rusqlite::Connection>>)->Value {
    let connection=pool.lock().unwrap();
    let mut tables=serde_json::Map::new();
    for table in ["platform_data","device_data","profile_data","school_data","teaql_id_space"] {
        let exists=connection.query_row("SELECT count(*) FROM sqlite_master WHERE type='table' AND name=?1",[table],|row|row.get::<_,i64>(0)).unwrap()!=0;
        if !exists {tables.insert(table.into(),Value::Null);continue;}
        let order=if table=="teaql_id_space" {"type_name"} else {"id"};
        let mut statement=connection.prepare(&format!("SELECT * FROM {table} ORDER BY {order}")).unwrap();
        let names=statement.column_names().into_iter().map(str::to_owned).collect::<Vec<_>>();
        let rows=statement.query_map([],|row|{
            let mut result=serde_json::Map::new();
            for(index,name)in names.iter().enumerate(){
                let value=match row.get_ref(index).unwrap(){
                    rusqlite::types::ValueRef::Null=>Value::Null,
                    rusqlite::types::ValueRef::Integer(v)=>json!(v),
                    rusqlite::types::ValueRef::Real(v)=>json!(v),
                    rusqlite::types::ValueRef::Text(v)=>json!(std::str::from_utf8(v).unwrap()),
                    _=>panic!("Unexpected sample SQLite value"),
                };result.insert(name.clone(),value);
            }Ok(Value::Object(result))
        }).unwrap().map(Result::unwrap).collect::<Vec<_>>();
        tables.insert(table.into(),json!(rows));
    }
    tables.insert("autocommit".into(),json!(connection.is_autocommit()));
    Value::Object(tables)
}
fn observe(input: &Value) -> Value {
    let pool = Arc::new(Mutex::new(rusqlite::Connection::open_in_memory().unwrap()));
    let user_context = wait(domain::service_runtime_from_pool(pool.clone()))
        .unwrap()
        .with_active_root("Platform", 1);
    {
        let connection = pool.lock().unwrap();
        connection.execute_batch("CREATE TABLE platform_data(id INTEGER PRIMARY KEY,name TEXT,version INTEGER);CREATE TABLE device_data(id INTEGER PRIMARY KEY,name TEXT,platform INTEGER,version INTEGER);CREATE TABLE profile_data(id INTEGER PRIMARY KEY,name TEXT,platform INTEGER,version INTEGER);CREATE TABLE school_data(id INTEGER PRIMARY KEY,name TEXT,platform INTEGER,version INTEGER);").unwrap();
        if input["root"] == true {
            connection
                .execute_batch("INSERT INTO platform_data VALUES(1,'existing root',1);")
                .unwrap();
        }
        if let Some(model) = input.get("fault_model").and_then(Value::as_str) {
            assert!(["device", "profile", "school"].contains(&model));
            let fail_at = input["fail_at"].as_u64().unwrap();
            connection.execute_batch(&format!("CREATE TRIGGER sample_failure BEFORE INSERT ON {model}_data WHEN NEW.id={fail_at} BEGIN SELECT RAISE(ABORT,'sample fixture write failed'); END;")).unwrap();
        }
        if input["root_query_error"] == true {
            connection
                .execute_batch("DROP TABLE platform_data;")
                .unwrap();
        }
    }
    let mut rounds = Vec::new();
    for _ in 0..input["rounds"].as_u64().unwrap() {
        let before=physical(&pool);
        let scale = match input["scale"].as_str().unwrap() {
            "Tiny" => SampleDataScale::Tiny,
            "Small" => SampleDataScale::Small,
            _ => SampleDataScale::Medium,
        };
        let result = wait(domain::generate_sample_data(
            &user_context,
            SampleDataPlan {
                scale,
                seed: input["seed"].as_u64().unwrap(),
            },
        ));
        let report = match result {
            Ok(report) => {
                json!({"generated":report.generated,"skipped":report.skipped.iter().map(|s|json!({"entity":s.entity,"reason":s.reason})).collect::<Vec<_>>(),"error":null})
            }
            Err(error) => json!({"error":error.to_string()}),
        };
        let connection = pool.lock().unwrap();
        let mut tables = serde_json::Map::new();
        for table in ["device_data", "profile_data", "school_data"] {
            let mut statement = connection
                .prepare(&format!(
                    "SELECT id,name,platform,version FROM {table} ORDER BY id"
                ))
                .unwrap();
            let rows = statement
                .query_map([], |row| {
                    Ok(json!([
                        row.get::<_, i64>(0)?,
                        row.get::<_, String>(1)?,
                        row.get::<_, Option<i64>>(2)?,
                        row.get::<_, i64>(3)?
                    ]))
                })
                .unwrap();
            tables.insert(
                table.into(),
                json!(rows.map(Result::unwrap).collect::<Vec<_>>()),
            );
        }
        drop(connection);
        rounds.push(json!({"report":report,"tables":tables,"before":before,"after":physical(&pool)}));
    }
    drop(user_context);
    json!({"rounds":rounds,"after_close":physical(&pool)})
}
fn automatic_schema()->Value {
    let pool=Arc::new(Mutex::new(rusqlite::Connection::open_in_memory().unwrap()));
    let user_context=wait(domain::service_runtime_from_pool(pool.clone())).unwrap();
    let before=physical(&pool);
    let error=wait(user_context.ensure_schema()).err().map(|error|error.to_string());
    let root=user_context.require_active_root("Platform").ok().map(|root|root.id);
    let after=physical(&pool);
    drop(user_context);
    json!({"before":before,"after":after,"after_close":physical(&pool),"error":error,"root":root})
}
fn main(){
    let input=include_str!(env!("TEAQL_SAMPLE_WORKFLOWS_CASES"));
    let corpus:Value=serde_json::from_str(input).unwrap();
    let cases:Vec<_>=corpus["cases"].as_array().unwrap().iter().filter(|case|case["kind"]=="relations")
        .map(|case|json!({"id":case["id"],"value":if case["family"]=="automatic_schema" {automatic_schema()} else {observe(&case["input"])}})).collect();
    println!("{}",json!({"input":input,"scope":"relations","cases":cases}));
}
