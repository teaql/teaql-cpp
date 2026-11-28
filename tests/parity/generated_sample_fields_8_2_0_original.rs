//! Complete unchanged generated sample entries under an admitted process clock.
use serde_json::{json, Value as Json};
use std::{collections::BTreeSet, future::Future, process::Command,
    task::{Context, Poll, Waker}, time::{Duration, Instant, SystemTime, UNIX_EPOCH}};

const SCHEMA: &str = "CREATE TABLE platform_data(id INTEGER PRIMARY KEY,name TEXT,version INTEGER);CREATE TABLE sample_record_data(id INTEGER PRIMARY KEY,platform INTEGER,label TEXT,quantity INTEGER,zero_bound INTEGER,negative_max INTEGER,signed_max INTEGER,wide_max INTEGER,negative_bound TEXT,amount NUMERIC(19,7),height REAL,optional_count INTEGER,active BOOLEAN,disabled BOOLEAN,optional_active BOOLEAN,day DATE,optional_day DATE,recorded_at INTEGER,optional_recorded_at INTEGER,clock_text TEXT,optional_clock_text TEXT,ratio REAL,payload TEXT,version INTEGER);CREATE TABLE sample_link_data(id INTEGER PRIMARY KEY,first_record INTEGER,second_record INTEGER,name TEXT,version INTEGER);";

fn ready<F: Future>(future: F) -> F::Output {
    let mut future = std::pin::pin!(future);
    match future.as_mut().poll(&mut Context::from_waker(Waker::noop())) {
        Poll::Ready(value) => value,
        Poll::Pending => panic!("The sample SQLite fixture must complete synchronously"),
    }
}

fn snapshot(executor: &domain::DataServiceMutationExecutor) -> Json {
    let pool = executor.connection();
    let connection = pool.lock().unwrap();
    let mut tables = serde_json::Map::new();
    for table in ["platform_data", "sample_record_data", "sample_link_data"] {
        let statement = connection.prepare(&format!("SELECT * FROM {table} LIMIT 0")).unwrap();
        let columns:Vec<_> = statement.column_names().into_iter().map(str::to_owned).collect();
        drop(statement);
        let pairs = columns.iter().map(|name| format!("'{name}',\"{name}\"")).collect::<Vec<_>>().join(",");
        let mut statement = connection.prepare(&format!("SELECT json_object({pairs}) FROM {table} ORDER BY id")).unwrap();
        let values:Vec<Json> = statement.query_map([], |row|row.get::<_,String>(0)).unwrap()
            .map(|row|serde_json::from_str(&row.unwrap()).unwrap()).collect();
        tables.insert(table.into(), json!(values));
    }
    tables.insert("autocommit".into(), json!(connection.is_autocommit()));
    Json::Object(tables)
}

fn observe(case: &Json) -> Json {
    let input = &case["input"];
    let wall = teaql_core::time::Timestamp::now().as_millis();
    let system_wall = SystemTime::now().duration_since(UNIX_EPOCH).unwrap().as_millis() as i64;
    let monotonic = Instant::now();
    std::thread::sleep(Duration::from_millis(2));
    let monotonic_advances = monotonic.elapsed() >= Duration::from_millis(1);
    let mut user_context = ready(domain::service_runtime(domain::ServiceRuntimeConfig {
        database_url: ":memory:".into(),
    })).unwrap().with_active_root("Platform", 1);
    user_context.disable_sql_log();
    user_context.set_business_clock(teaql_runtime::FixedBusinessClock::new(
        teaql_core::time::Timestamp(1_700_000_000_000).to_datetime()));
    let executor = user_context.require_resource::<domain::DataServiceMutationExecutor>().unwrap().clone();
    {
        let pool = executor.connection();
        let connection = pool.lock().unwrap();
        let schema = if input["kind"]=="temporal" {SCHEMA.replace(",payload TEXT", "")} else {SCHEMA.into()};
        connection.execute_batch(&schema).unwrap();
        if input["root"]==true {
            connection.execute_batch("INSERT INTO platform_data VALUES(1,'existing root',1);").unwrap();
        }
    }
    let mut rounds = Vec::new();
    for _ in 0..input["rounds"].as_u64().unwrap() {
        let before = snapshot(&executor);
        let scale = match input["scale"].as_str().unwrap() {
            "Tiny" => domain::SampleDataScale::Tiny,
            "Small" => domain::SampleDataScale::Small,
            _ => panic!("Unexpected sample-field scale"),
        };
        let report = match ready(domain::generate_sample_data(&user_context,
            domain::SampleDataPlan {scale, seed:input["seed"].as_u64().unwrap()})) {
            Ok(report) => json!({"generated":report.generated, "error":null,
                "skipped":report.skipped.iter().map(|skip|json!({"entity":skip.entity,"reason":skip.reason})).collect::<Vec<_>>()}),
            Err(error) => json!({"error":error.to_string()}),
        };
        rounds.push(json!({"before":before,"report":report,"after":snapshot(&executor)}));
    }
    json!({"id":case["id"],"value":{"wall_millis":wall,"system_wall_millis":system_wall,
        "monotonic_advances":monotonic_advances,"rounds":rounds}})
}

fn main() {
    let input = include_str!(env!("TEAQL_GENERATED_SAMPLE_FIELDS_CASES"));
    let corpus:Json = serde_json::from_str(input).unwrap();
    let kind = env!("TEAQL_SAMPLE_FIELDS_KIND");
    let cases:Vec<_> = corpus["cases"].as_array().unwrap().iter()
        .filter(|case|case["input"]["kind"]==kind).collect();
    if let Some(clock) = std::env::args().nth(1) {
        let clock:i64 = clock.parse().unwrap();
        let values:Vec<_> = cases.iter().filter(|case|case["input"]["wall_millis"]==clock)
            .map(|case|observe(case)).collect();
        println!("{}", json!(values));
        return;
    }
    let clocks:BTreeSet<_> = cases.iter().map(|case|case["input"]["wall_millis"].as_i64().unwrap()).collect();
    let mut values = Vec::new();
    for clock in clocks {
        let result = Command::new(std::env::current_exe().unwrap()).arg(clock.to_string())
            .env("TEAQL_TEST_SAMPLE_WALL_MILLIS", clock.to_string()).output().unwrap();
        if !result.status.success() {
            panic!("Clock child failed: {}", String::from_utf8_lossy(&result.stderr));
        }
        let group:Vec<Json> = serde_json::from_slice(&result.stdout).unwrap();
        values.extend(group);
    }
    let ordered:Vec<_> = cases.iter().map(|case|values.iter().find(|value|value["id"]==case["id"]).unwrap()).collect();
    println!("{}", json!({"input":input,"kind":kind,"cases":ordered}));
}
