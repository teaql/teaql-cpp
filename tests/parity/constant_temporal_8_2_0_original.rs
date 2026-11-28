//! Current unchanged constant bootstrap with independently controlled clocks.
extern crate rusqlite;
extern crate teaql_provider_sqlite;
use serde_json::{json, Value as Json};
use std::{future::Future, io::{self, BufRead}, sync::{Arc, Mutex}, task::{Context, Poll, Wake, Waker}};
use teaql_provider_sqlite::SqliteProviderExt;
use std::{collections::BTreeSet, process::Command, time::{Duration, Instant, SystemTime, UNIX_EPOCH}};

fn wait<T>(future: impl Future<Output = T>) -> T {
    struct NoWake;
    impl Wake for NoWake { fn wake(self: Arc<Self>) {} }
    let mut future = Box::pin(future);
    let waker = Waker::from(Arc::new(NoWake));
    let mut context = Context::from_waker(&waker);
    loop {
        if let Poll::Ready(value) = future.as_mut().poll(&mut context) {
            return value;
        }
    }
}

fn database(connection: &rusqlite::Connection) -> Json {
    let mut result = serde_json::Map::new();
    for table in ["platform_data", "priority_data", "label_data", "teaql_id_space"] {
        let order = if table == "teaql_id_space" { "type_name" } else { "id" };
        let mut statement = connection.prepare(&format!("SELECT * FROM {table} ORDER BY {order}")).unwrap();
        let names = statement.column_names().into_iter().map(str::to_owned).collect::<Vec<_>>();
        let rows = statement.query_map([], |row| {
            let mut object = serde_json::Map::new();
            for (index, name) in names.iter().enumerate() {
                let value = match row.get_ref(index).unwrap() {
                    rusqlite::types::ValueRef::Null => Json::Null,
                    rusqlite::types::ValueRef::Integer(value) => json!(value),
                    rusqlite::types::ValueRef::Real(value) => json!(value),
                    rusqlite::types::ValueRef::Text(value) => json!(std::str::from_utf8(value).unwrap()),
                    _ => panic!("unexpected temporal fixture SQLite value"),
                };
                object.insert(name.clone(), value);
            }
            Ok(Json::Object(object))
        }).unwrap().map(Result::unwrap).collect::<Vec<_>>();
        result.insert(table.into(), json!(rows));
    }
    Json::Object(result)
}

fn create(pool: &Arc<Mutex<rusqlite::Connection>>, mode: &str, business_millis: i64) -> teaql_runtime::UserContext {
    let module = match mode {
        "plain" => domain::module(),
        "checker" => domain::module_with_checkers(),
        "behavior" => domain::module_with_behaviors(),
        "combined" => domain::module_with_behaviors_and_checkers(),
        _ => panic!("unknown temporal module mode"),
    };
    let transport = domain::DataServiceMutationExecutor::new(pool.clone());
    let mut user_context = module.into_context();
    user_context.set_internal_id_generator(domain::DataServiceIdGenerator::from_executor(transport.clone()));
    user_context.use_sqlite_provider(transport.clone());
    let executor = domain::ServiceRuntimeExecutor::new(transport);
    user_context.register_executor(executor.clone());
    user_context.insert_resource(executor);
    user_context.set_business_clock(teaql_runtime::FixedBusinessClock::new(
        teaql_core::time::Timestamp(business_millis).to_datetime()));
    user_context.disable_sql_log();
    user_context
}

fn observe(input: &Json) -> Json {
    let pool = Arc::new(Mutex::new(rusqlite::Connection::open_in_memory().unwrap()));
    let business_millis = input["business_millis"].as_i64().unwrap();
    let wall = teaql_core::time::Timestamp::now().as_millis();
    let system_wall = SystemTime::now().duration_since(UNIX_EPOCH).unwrap().as_millis() as i64;
    let monotonic = Instant::now();
    std::thread::sleep(Duration::from_millis(2));
    let monotonic_advances = monotonic.elapsed() >= Duration::from_millis(1);
    let warmup = create(&pool, "combined", business_millis);
    let result = wait(warmup.ensure_schema());
    if let Err(error) = result {
        return json!({"wall_millis":wall,"system_wall_millis":system_wall,"monotonic_advances":monotonic_advances,"warmup_error":error.to_string()});
    }
    drop(warmup);
    let sql = match input["state"].as_str().unwrap() {
        "empty" => "DELETE FROM label_data;DELETE FROM priority_data;DELETE FROM platform_data;",
        "existing" => "",
        "corrupt" => "UPDATE priority_data SET name='stale',instant=0,clock='stale',optional_clock=NULL,created_at=0,updated_at=0 WHERE id=1;",
        "missing" => "DELETE FROM label_data WHERE id=32;DELETE FROM priority_data WHERE id=22;",
        "deleted" => "UPDATE priority_data SET version=-1 WHERE id=1;",
        "extra" => "INSERT INTO label_data(id,code,platform,priority,version) VALUES(99,'CUSTOM',1,1,7);",
        _ => panic!("unknown temporal fixture state"),
    };
    pool.lock().unwrap().execute_batch(sql).unwrap();
    let mut rounds = Vec::new();
    for index in 0..input["rounds"].as_u64().unwrap() {
        let wall = input["wall_millis"].as_i64().unwrap() + (index as i64 + 1) * input["tick_per_round"].as_i64().unwrap();
        // Single-threaded observer using the pre-existing test-only process clock.
        unsafe { std::env::set_var("TEAQL_TEST_SAMPLE_WALL_MILLIS", wall.to_string()); }
        let mut user_context = create(&pool, input["module"].as_str().unwrap(), business_millis);
        if input["logging"] == true { user_context.enable_all_sql_log(); }
        let before = database(&pool.lock().unwrap());
        let result = wait(user_context.ensure_schema());
        let evidence = user_context.last_fix_evidence().iter().map(|item| json!({
            "entity":item.entity_type,"path":item.model_path,"source":format!("{:?}",item.source),"label":item.source_label
        })).collect::<Vec<_>>();
        let logs = user_context.sql_logs().iter().map(|entry| json!({
            "sql":entry.sql,"params":entry.params.iter().map(|value|format!("{value:?}")).collect::<Vec<_>>(),
            "comment":entry.comment,"purpose":entry.purpose,"audit_as":entry.audit_reason
        })).collect::<Vec<_>>();
        let after=database(&pool.lock().unwrap());
        let error=result.err().map(|error|error.to_string());
        let root=user_context.require_active_root("Platform").ok().map(|root|root.id);
        let business=user_context.business_time().timestamp_millis();
        drop(user_context);
        let after_close=database(&pool.lock().unwrap());
        rounds.push(json!({"before":before,"after":after,"after_close":after_close,
            "wall_millis":teaql_core::time::Timestamp::now().as_millis(),
            "error":error,"root":root,"business_millis":business,"evidence":evidence,"logs":logs}));
    }
    unsafe { std::env::set_var("TEAQL_TEST_SAMPLE_WALL_MILLIS", input["wall_millis"].as_i64().unwrap().to_string()); }
    json!({"wall_millis":teaql_core::time::Timestamp::now().as_millis(),"system_wall_millis":system_wall,"monotonic_advances":monotonic_advances,"rounds":rounds})
}

fn boundaries()->Vec<Json> {
    let previous=std::env::var_os("TEAQL_TEST_SAMPLE_WALL_MILLIS");
    let mut values=Vec::new();
    for wall in [-1001_i64,-1,0,1,1790812800123] {
        unsafe {std::env::set_var("TEAQL_TEST_SAMPLE_WALL_MILLIS",wall.to_string());}
        for mode in ["timestamp","utc","negative_value"] {
            // Run before any runtime/logger assembly; preserve actual panic stderr.
            let result=std::panic::catch_unwind(||match mode {
                "timestamp"=>vec![teaql_core::time::Timestamp::now().as_millis()],
                "utc"=>vec![teaql_runtime::BusinessClock::business_time(&teaql_runtime::SystemBusinessClock).timestamp_millis()],
                _=>vec![teaql_core::time::Timestamp(-1).as_millis(),teaql_core::time::Timestamp(-1).to_datetime().timestamp_millis()],
            });
            values.push(match result {
                Ok(value)=>json!({"wall_millis":wall,"mode":mode,"failed":false,"value":value}),
                Err(_)=>json!({"wall_millis":wall,"mode":mode,"failed":true,"value":null}),
            });
        }
    }
    unsafe {match previous {Some(value)=>std::env::set_var("TEAQL_TEST_SAMPLE_WALL_MILLIS",value),None=>std::env::remove_var("TEAQL_TEST_SAMPLE_WALL_MILLIS")};}
    values
}
fn main() {
    let input=include_str!(env!("TEAQL_CONSTANT_TEMPORAL_CASES"));
    let corpus:Json=serde_json::from_str(input).unwrap();
    let kind=env!("TEAQL_CONSTANT_TEMPORAL_KIND");
    let cases:Vec<_>=corpus["cases"].as_array().unwrap().iter().filter(|case|case["kind"]==kind).collect();
    if let Some(clock)=std::env::args().nth(1) {
        let clock:i64=clock.parse().unwrap();
        let values:Vec<_>=cases.iter().filter(|case|case["input"]["wall_millis"]==clock)
            .map(|case|json!({"id":case["id"],"value":observe(&case["input"])})).collect();
        println!("{}",json!(values));
        return;
    }
    let boundary=boundaries();
    let clocks:BTreeSet<_>=cases.iter().map(|case|case["input"]["wall_millis"].as_i64().unwrap()).collect();
    let mut values=Vec::new();
    for clock in clocks {
        let result=Command::new(std::env::current_exe().unwrap()).arg(clock.to_string())
            .env("TEAQL_TEST_SAMPLE_WALL_MILLIS",clock.to_string()).output().unwrap();
        if !result.status.success() {panic!("Clock group failed: {}",String::from_utf8_lossy(&result.stderr));}
        let group:Vec<Json>=serde_json::from_slice(&result.stdout).unwrap();
        values.extend(group);
    }
    let ordered:Vec<_>=cases.iter().map(|case|values.iter().find(|value|value["id"]==case["id"]).unwrap()).collect();
    println!("{}",json!({"input":input,"kind":kind,"cases":ordered,"boundaries":boundary}));
}
