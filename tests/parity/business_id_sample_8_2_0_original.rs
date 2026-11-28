//! Original generated sample entry with real provider IDs, complete audit and Info observations.
use serde_json::{json,Value as Json};
use std::{sync::{Arc,Mutex},future::Future,task::{Context,Poll,Waker}};
use teaql_provider_sqlite::SqliteProviderExt;
extern crate log;
extern crate rusqlite;
extern crate teaql_provider_sqlite;
use teaql_runtime::UserContext;
fn ready<F:Future>(future:F)->F::Output {
    let mut future=std::pin::pin!(future);
    match future.as_mut().poll(&mut Context::from_waker(Waker::noop())) {
        Poll::Ready(value)=>value,Poll::Pending=>panic!("Local SQLite sample fixture must complete synchronously"),
    }
}
fn snapshot(connection:&rusqlite::Connection)->Json {
    json!({"tenant":table(connection,"tenant_data"),"receipt":table(connection,"receipt_data"),
        "ticket":table(connection,"ticket_data"),"ids":table(connection,"teaql_id_space"),
        "allocations":table(connection,"teaql_business_id_space"),"autocommit":connection.is_autocommit()})
}
fn table(connection: &rusqlite::Connection, name: &str) -> Json {
    let exists: i64 = connection
        .query_row(
            "SELECT count(*) FROM sqlite_master WHERE type='table' AND name=?1",
            [name],
            |row| row.get(0),
        )
        .unwrap();
    if exists == 0 {
        return Json::Null;
    }
    let mut query = connection
        .prepare(&format!("SELECT * FROM {name} ORDER BY 1"))
        .unwrap();
    let names = query
        .column_names()
        .into_iter()
        .map(str::to_owned)
        .collect::<Vec<_>>();
    let rows = query
        .query_map([], |row| {
            let mut output = serde_json::Map::new();
            for (index, name) in names.iter().enumerate() {
                let value = match row.get_ref(index).unwrap() {
                    rusqlite::types::ValueRef::Null => Json::Null,
                    rusqlite::types::ValueRef::Integer(value) => json!(value),
                    rusqlite::types::ValueRef::Real(value) => json!(value),
                    rusqlite::types::ValueRef::Text(value) => {
                        json!(String::from_utf8(value.to_vec()).unwrap())
                    }
                    rusqlite::types::ValueRef::Blob(_) => panic!("Unexpected sample blob"),
                };
                output.insert(name.clone(), value);
            }
            Ok(Json::Object(output))
        })
        .unwrap();
    json!(rows.map(Result::unwrap).collect::<Vec<_>>())
}

struct Audits(Arc<Mutex<Vec<Json>>>);
impl teaql_runtime::SafeAuditEventSink for Audits {
    fn on_safe_event(
        &self,
        _: &UserContext,
        event: &teaql_runtime::SafeAuditEvent,
    ) -> Result<(), teaql_runtime::RuntimeError> {
        let fields: Vec<_> = event
            .fields
            .iter()
            .map(|field| {
                json!({
                    "name": field.name, "value": field.value, "masked": field.masked,
                    "truncated": field.truncated, "raw_length": field.raw_length,
                    "output_length": field.output_length, "mask_reason": field.mask_reason,
                    "truncate_reason": field.truncate_reason,
                })
            })
            .collect();
        let trace: Vec<_> = event
            .trace_chain
            .iter()
            .map(|frame| {
                json!({
                    "kind": format!("{:?}", frame.kind), "entity": frame.entity_type,
                    "id": frame.entity_id, "comment": frame.comment,
                })
            })
            .collect();
        self.0.lock().unwrap().push(json!({
            "kind": format!("{:?}", event.kind), "entity": event.entity,
            "id": event.entity_id, "fields": fields, "trace": trace,
            "governance": event.mutation_governance.as_ref().map(|value|format!("{value:?}")),
            "bootstrap": event.bootstrap_audit.as_ref().map(|value|json!({
                "actor":value.actor,"category":value.category,"reason":value.reason,"version":value.resulting_version})),
        }));
        Ok(())
    }
}

struct Collector {
    enabled: std::sync::atomic::AtomicBool,
    records: Mutex<Vec<Json>>,
}
static LOGGER: Collector = Collector {
    enabled: std::sync::atomic::AtomicBool::new(true),
    records: Mutex::new(Vec::new()),
};
impl log::Log for Collector {
    fn enabled(&self, m: &log::Metadata) -> bool {
        self.enabled.load(std::sync::atomic::Ordering::Relaxed)
            && m.level() == log::Level::Info
            && m.target().ends_with("::sample_data")
    }
    fn log(&self, r: &log::Record) {
        if self.enabled(r.metadata()) {
            self.records.lock().unwrap().push(json!({"level":r.level().to_string(),"target":r.target(),"message":r.args().to_string()}));
        }
    }
    fn flush(&self) {}
}

fn observe(input: &Json, diagnostics: &Json) -> Json {
    let pool = Arc::new(Mutex::new(rusqlite::Connection::open_in_memory().unwrap()));
    let module = match input["module"].as_str().unwrap() {
        "plain" => domain::module(),
        "checker" => domain::module_with_checkers(),
        "behavior" => domain::module_with_behaviors(),
        "combined" => domain::module_with_behaviors_and_checkers(),
        _ => panic!("Unknown module"),
    };
    let mut user_context = module.into_context();
    user_context.set_trace_id(diagnostics["trace_id"].as_str().unwrap());
    user_context.set_user_identifier(diagnostics["user_identifier"].as_str().unwrap());
    user_context.disable_sql_log();
    let transport = domain::DataServiceMutationExecutor::new(pool.clone());
    user_context.set_internal_id_generator(domain::DataServiceIdGenerator::from_executor(transport.clone()));
    user_context.use_sqlite_provider(transport.clone());
    user_context.set_business_id_infrastructure(domain::DataServiceBusinessIdAllocator::from_executor(transport.clone()));
    if input["key"] == true {
        let bytes = std::array::from_fn(|index| index as u8);
        let key = teaql_runtime::BusinessIdEncodingKey::new(1, bytes).unwrap();
        user_context.set_business_id_key_provider(teaql_runtime::StaticBusinessIdKeyProvider::new(key)).unwrap();
    }
    user_context.set_business_clock(teaql_runtime::FixedBusinessClock::new(
        "2023-11-14T22:13:20Z".parse().unwrap()));
    let executor = domain::ServiceRuntimeExecutor::new(transport);
    user_context.register_executor(executor.clone());
    user_context.insert_resource(executor);
    let audits=Arc::new(Mutex::new(Vec::new()));
    user_context.set_custom_event_sink(Audits(audits.clone()));
    LOGGER.records.lock().unwrap().clear();
    let schema_before=snapshot(&pool.lock().unwrap());
    let schema_error=ready(user_context.ensure_schema()).err().map(|e|e.to_string());
    let schema_stored=snapshot(&pool.lock().unwrap());
    if schema_error.is_some() {
        drop(user_context);
        return json!({"schema_error":schema_error,"schema_before":schema_before,
            "schema_stored":schema_stored,"prepared":Json::Null,"rounds":[],
            "after_close":snapshot(&pool.lock().unwrap())});
    }
    {
        let connection = pool.lock().unwrap();
        if input["root"] == "missing" {
            connection.execute_batch("DELETE FROM tenant_data;").unwrap();
        }
        if let Some(target) = input.get("fault").and_then(Json::as_str) {
            assert!(["receipt", "ticket"].contains(&target));
            connection.execute_batch(&format!("CREATE TRIGGER sample_failure BEFORE INSERT ON {target}_data WHEN NEW.id=3 BEGIN SELECT RAISE(ABORT,'sample Business-ID fixture failed'); END;")).unwrap();
        }
    }
    let prepared=snapshot(&pool.lock().unwrap());
    user_context.enable_all_sql_log();
    let mut rounds = Vec::new();
    for _ in 0..input["rounds"].as_u64().unwrap() {
        user_context.clear_sql_logs();
        audits.lock().unwrap().clear();
        LOGGER.records.lock().unwrap().clear();
        let before = snapshot(&pool.lock().unwrap());
        let scale = if input["scale"] == "Small" { domain::SampleDataScale::Small } else { domain::SampleDataScale::Tiny };
        let result = ready(domain::generate_sample_data(&user_context, domain::SampleDataPlan {
            scale, seed:input["seed"].as_u64().unwrap(),
        }));
        let report = match result {
            Ok(value) => json!({"generated":value.generated,
                "skipped":value.skipped.iter().map(|value|json!({"entity":value.entity,"reason":value.reason})).collect::<Vec<_>>(),"error":null}),
            Err(error) => json!({"error":error.to_string()}),
        };
        let logs = user_context.sql_logs().iter().map(|entry|json!({
            "context":format!("{:?}",entry.log_context),"operation":format!("{:?}",entry.operation),
            "sql":entry.sql,"params":entry.params.iter().map(|value|format!("{value:?}")).collect::<Vec<_>>(),
            "comment":entry.comment,"purpose":entry.purpose,"audit_reason":entry.audit_reason,
            "trace":format!("{:?}",entry.trace_path),"trace_chain":format!("{:?}",entry.trace_chain),"debug_sql":entry.debug_sql,"pretty_sql":entry.pretty_sql,
            "result_count":entry.result_count,"result_type":entry.result_type,"affected_rows":entry.affected_rows,"summary":entry.result_summary,
        })).collect::<Vec<_>>();
        let source_records=LOGGER.records.lock().unwrap().clone();
        let messages:Vec<_>=source_records.iter().map(|r|r["message"].clone()).collect();
        let evidence:Vec<_>=user_context.last_fix_evidence().iter().map(|e|json!({
            "entity":e.entity_type,"path":e.model_path,"source":format!("{:?}",e.source),"label":e.source_label})).collect();
        rounds.push(json!({"before":before,"report":report,"after":snapshot(&pool.lock().unwrap()),
            "logs":logs,"messages":messages,"source_records":source_records,
            "audits":audits.lock().unwrap().clone(),"fix_evidence":evidence}));
    }
    drop(user_context);
    json!({"schema_error":null,"schema_before":schema_before,"schema_stored":schema_stored,
        "prepared":prepared,"rounds":rounds,"after_close":snapshot(&pool.lock().unwrap())})
}


fn main() {
    let input=include_str!(env!("TEAQL_BUSINESS_ID_SAMPLE_CASES"));
    let corpus:Json=serde_json::from_str(input).unwrap();
    log::set_logger(&LOGGER).unwrap();
    log::set_max_level(log::LevelFilter::Info);
    let cases:Vec<_>=corpus["cases"].as_array().unwrap().iter()
        .map(|case|json!({"id":case["id"],"value":observe(&case["input"], &corpus["observation_context"])})).collect();
    println!("{}",json!({"input":input,"family":"full","cases":cases}));
}
