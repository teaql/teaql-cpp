//! Observe complete unchanged operand SDKs through their actual SQLite runtime.
extern crate rusqlite;
extern crate teaql_provider_sqlite;
use domain::{AuditedSave as _, E, Q};
use serde_json::{json, Value as Json};
use std::{
    collections::BTreeMap,
    future::Future,
    sync::{Arc, Mutex},
    task::{Context, Poll, Waker},
};
use teaql_core::{Entity, Value};
use teaql_provider_sqlite::SqliteProviderExt;
use teaql_runtime::{RuntimeError, SafeAuditEvent, SafeAuditEventSink, UserContext};

fn ready<F: Future>(future: F) -> F::Output {
    let mut future = std::pin::pin!(future);
    match future.as_mut().poll(&mut Context::from_waker(Waker::noop())) {
        Poll::Ready(value) => value,
        Poll::Pending => panic!("The local operand SQLite fixture must finish synchronously"),
    }
}

fn physical(pool: &Arc<Mutex<rusqlite::Connection>>) -> Json {
    let connection = pool.lock().unwrap();
    let mut result = serde_json::Map::new();
    for table in ["platform_data", "item_data", "child_data", "teaql_id_space"] {
        let present: bool = connection.query_row(
            "SELECT EXISTS(SELECT 1 FROM sqlite_master WHERE type='table' AND name=?)",
            [table], |row| row.get(0),
        ).unwrap();
        if !present {
            result.insert(table.into(), Json::Null);
            continue;
        }
        let mut statement = connection.prepare(&format!("SELECT * FROM {table} ORDER BY 1")).unwrap();
        let columns = statement.column_names().into_iter().map(str::to_owned).collect::<Vec<_>>();
        let rows = statement.query_map([], |row| {
            let mut values = serde_json::Map::new();
            for (index, name) in columns.iter().enumerate() {
                let value = match row.get_ref(index).unwrap() {
                    rusqlite::types::ValueRef::Null => Json::Null,
                    rusqlite::types::ValueRef::Integer(value) => json!(value),
                    rusqlite::types::ValueRef::Real(value) => json!(value),
                    rusqlite::types::ValueRef::Text(value) => json!(std::str::from_utf8(value).unwrap()),
                    _ => panic!("Unexpected operand SQLite storage class"),
                };
                values.insert(name.clone(), value);
            }
            Ok(Json::Object(values))
        }).unwrap().map(Result::unwrap).collect::<Vec<_>>();
        result.insert(table.into(), json!(rows));
    }
    result.insert("autocommit".into(), json!(connection.is_autocommit()));
    Json::Object(result)
}

struct Sink(Arc<Mutex<Vec<Json>>>);
impl SafeAuditEventSink for Sink {
    fn on_safe_event(&self, _: &UserContext, event: &SafeAuditEvent) -> Result<(), RuntimeError> {
        let fields = event.fields.iter().map(|field| json!({
            "name": field.name, "value": field.value, "masked": field.masked,
            "truncated": field.truncated, "raw_length": field.raw_length,
            "output_length": field.output_length, "mask_reason": field.mask_reason,
            "truncate_reason": field.truncate_reason,
        })).collect::<Vec<_>>();
        let trace = event.trace_chain.iter().map(|frame| json!({
            "kind": format!("{:?}", frame.kind), "entity": frame.entity_type,
            "id": frame.entity_id, "comment": frame.comment,
        })).collect::<Vec<_>>();
        self.0.lock().unwrap().push(json!({
            "kind": format!("{:?}", event.kind), "entity": event.entity,
            "id": event.entity_id, "fields": fields, "trace": trace,
        }));
        Ok(())
    }
}

fn logs(user_context: &UserContext) -> Json {
    json!(user_context.sql_logs().iter().map(|entry| json!({
        "context": format!("{:?}", entry.log_context), "operation": format!("{:?}", entry.operation),
        "sql": entry.sql, "params": entry.params.iter().map(|value| format!("{value:?}")).collect::<Vec<_>>(),
        "comment": entry.comment, "purpose": entry.purpose, "audit_reason": entry.audit_reason,
        "trace": format!("{:?}", entry.trace_path), "trace_chain": format!("{:?}", entry.trace_chain),
        "debug_sql": entry.debug_sql, "pretty_sql": entry.pretty_sql,
        "result_count": entry.result_count, "result_type": entry.result_type,
        "affected_rows": entry.affected_rows, "summary": entry.result_summary,
    })).collect::<Vec<_>>())
}

macro_rules! evaluated {
    ($expression:expr) => {
        match $expression.try_eval() {
            Ok(value) => json!({"ok": true, "value": value, "wire": null, "human": null}),
            Err(error) => json!({"ok": false, "value": null, "wire": error.to_wire(), "human": error.to_string()}),
        }
    };
}

macro_rules! secret_expression {
    (Item, $entity:expr) => { Json::Null };
    (Child, $entity:expr) => { evaluated!(E::child($entity).get_secret()) };
}

macro_rules! read_views {
    ($model:ident, $full:expr, $minimal:expr, $factory:path, $id:expr, $context:expr) => {{
        let mut views = serde_json::Map::new();
        for minimal in [false, true] {
            let query = if minimal { $minimal.select_integer_text() } else { $full };
            let before = $context.sql_logs().len();
            let result = ready(query.with_id_is($id).comment("Read an operand entity projection")
                .purpose("Verify actual typed Q E and loaded state").execute_for_one($context));
            let query_statements = $context.sql_logs().len() - before;
            let observed = match result {
                Err(error) => json!({"error": error.to_string(), "values": null, "expressions": null,
                    "query_statements": query_statements, "e_statements": 0}),
                Ok(None) => json!({"error": null, "values": null, "expressions": null,
                    "query_statements": query_statements, "e_statements": 0}),
                Ok(Some(entity)) => {
                    let values = entity.clone().into_values().into_iter()
                        .map(|(key, value)| (key.to_owned(), value.to_json_value())).collect::<BTreeMap<_, _>>();
                    let before = $context.sql_logs().len();
                    let expressions = json!({
                        "integer_text": evaluated!(($factory)(&entity).get_integer_text()),
                        "bool_text": evaluated!(($factory)(&entity).get_bool_text()),
                        "decimal_text": evaluated!(($factory)(&entity).get_decimal_text()),
                        "float_text": evaluated!(($factory)(&entity).get_float_text()),
                        "string_text": evaluated!(($factory)(&entity).get_string_text()),
                        "ordinary": evaluated!(($factory)(&entity).get_ordinary()),
                        "secret": secret_expression!($model, &entity),
                    });
                    json!({"error": null, "values": values, "expressions": expressions,
                        "query_statements": query_statements, "e_statements": $context.sql_logs().len() - before})
                }
            };
            views.insert(if minimal { "minimal" } else { "full" }.into(), observed);
        }
        Json::Object(views)
    }};
}

macro_rules! fill_secret {
    (Item, $entity:expr, $text:expr) => {};
    (Child, $entity:expr, $text:expr) => { $entity.update_secret($text); };
}

macro_rules! typed_operation {
    ($model:ident, $full:expr, $minimal:expr, $factory:path, $context:expr, $input:expr, $corpus:expr, $kind:expr) => {{
        let mut entity = $full.comment("Create an operand entity")
            .purpose("Verify generated typed mutations and audit operands").new_entity($context);
        let payload = $input["payload"].as_str().unwrap();
        let text = $corpus[if payload == "unicode" { "unicode_payload" } else { "ascii_payload" }].as_str().unwrap();
        let nullable_scalars = payload == "nullable" && $kind.ends_with("_optional");
        if nullable_scalars {
            entity.update_integer_text(Value::Null).update_bool_text(Value::Null)
                .update_decimal_text(Value::Null).update_float_text(Value::Null).update_string_text(Value::Null);
        } else {
            entity.update_integer_text(17_i64).update_bool_text(true)
                .update_decimal_text(teaql_core::Decimal::from(17)).update_float_text(1.25_f32)
                .update_string_text(text);
        }
        if $kind.starts_with("json_") {
            entity.update_ordinary(if payload == "nullable" { Value::Null } else {
                Value::Json(json!({"ok": true, "n": 17, "text": text}))
            });
        } else {
            entity.update_ordinary(if nullable_scalars { Value::Null } else { Value::I64(17) });
        }
        fill_secret!($model, entity, text);
        let id = entity.id();
        let result = ready(entity.audit_as("Write actual operand values").save($context));
        let outcome = json!({"ok": result.is_ok(), "error": result.err().map(|error| error.to_string()), "id": id});
        let views = read_views!($model, $full, $minimal, $factory, id, $context);
        json!({"outcome": outcome, "views": views})
    }};
}

fn observe(case: &Json, corpus: &Json, kind: &str) -> Json {
    let input = &case["input"];
    let pool = Arc::new(Mutex::new(rusqlite::Connection::open_in_memory().unwrap()));
    let module = match input["module"].as_str().unwrap() {
        "plain" => domain::module(), "checker" => domain::module_with_checkers(),
        "behavior" => domain::module_with_behaviors(), "combined" => domain::module_with_behaviors_and_checkers(),
        _ => panic!("Unknown operand module factory"),
    };
    let mut user_context = module.into_context();
    let transport = domain::DataServiceMutationExecutor::new(pool.clone());
    user_context.set_internal_id_generator(domain::DataServiceIdGenerator::from_executor(transport.clone()));
    user_context.use_sqlite_provider(transport.clone());
    let executor = domain::ServiceRuntimeExecutor::new(transport);
    user_context.register_executor(executor.clone());
    user_context.insert_resource(executor);
    user_context.set_business_clock(teaql_runtime::FixedBusinessClock::new(
        teaql_core::time::Timestamp(1_700_000_000_000).to_datetime()));
    user_context.disable_sql_log();
    let schema_error = ready(user_context.ensure_schema()).err().map(|error| error.to_string());
    let schema_stored = physical(&pool);
    if let Some(error) = schema_error {
        drop(user_context);
        return json!({"schema_error": error, "schema_stored": schema_stored,
            "operations": [], "after_close": physical(&pool)});
    }
    let audits = Arc::new(Mutex::new(Vec::new()));
    user_context.set_custom_event_sink(Sink(audits.clone()));
    if input["logging"] == true {
        user_context.enable_all_sql_log();
    }
    if case["family"] == "sample" {
        let connection = pool.lock().unwrap();
        match input["root"].as_str().unwrap() {
            "present" => {},
            "missing" => connection.execute_batch("PRAGMA foreign_keys=OFF; DELETE FROM platform_data; PRAGMA foreign_keys=ON;").unwrap(),
            "query_error" => connection.execute_batch("PRAGMA foreign_keys=OFF; DROP TABLE platform_data; PRAGMA foreign_keys=ON;").unwrap(),
            _ => panic!("Unknown operand root fixture"),
        }
        if let Some(table) = input["fault_model"].as_str() {
            if table != "item" { panic!("Unknown operand sample trigger"); }
            connection.execute_batch(&format!("CREATE TRIGGER operand_failure BEFORE INSERT ON {table}_data WHEN NEW.id={} BEGIN SELECT RAISE(ABORT,'operand fixture write failed'); END;", input["fail_at"].as_u64().unwrap())).unwrap();
        }
    } else {
        user_context.set_internal_id_generator(teaql_runtime::AtomicCounterIdGenerator::new(1000));
        if input["fault"] == true {
            let table = if input["entity"] == "Child" { "child_data" } else { "item_data" };
            pool.lock().unwrap().execute_batch(&format!("CREATE TRIGGER operand_failure BEFORE INSERT ON {table} WHEN NEW.id=1001 BEGIN SELECT RAISE(ABORT,'operand fixture write failed'); END;")).unwrap();
        }
    }
    let mut operations = Vec::new();
    let rounds = if case["family"] == "sample" { input["rounds"].as_u64().unwrap() } else { 1 };
    for _ in 0..rounds {
        user_context.clear_sql_logs();
        audits.lock().unwrap().clear();
        let before = physical(&pool);
        let value = if case["family"] == "sample" {
            let scale = if input["scale"] == "Small" { domain::SampleDataScale::Small } else { domain::SampleDataScale::Tiny };
            match ready(domain::generate_sample_data(&user_context, domain::SampleDataPlan { scale, seed: input["seed"].as_u64().unwrap() })) {
                Ok(report) => json!({"error": null, "generated": report.generated,
                    "skipped": report.skipped.iter().map(|skip| json!({"entity": skip.entity, "reason": skip.reason})).collect::<Vec<_>>()}),
                Err(error) => json!({"error": error.to_string()}),
            }
        } else if input["entity"] == "Child" {
            typed_operation!(Child, Q::children(), Q::children_minimal(), E::child, &user_context, input, corpus, kind)
        } else {
            typed_operation!(Item, Q::items(), Q::items_minimal(), E::item, &user_context, input, corpus, kind)
        };
        operations.push(json!({"before": before, "value": value, "after": physical(&pool),
            "audits": audits.lock().unwrap().clone(), "logs": logs(&user_context)}));
    }
    drop(user_context);
    json!({"schema_error": null, "schema_stored": schema_stored,
        "operations": operations, "after_close": physical(&pool)})
}

fn main() {
    let input = include_str!(env!("TEAQL_SAMPLE_OPERANDS_CASES"));
    let kind = env!("TEAQL_SAMPLE_OPERANDS_KIND");
    let corpus: Json = serde_json::from_str(input).unwrap();
    let cases = corpus["cases"].as_array().unwrap().iter().filter(|case| case["kind"] == kind)
        .map(|case| json!({"id": case["id"], "value": observe(case, &corpus, kind)})).collect::<Vec<_>>();
    println!("{}", json!({"input": input, "kind": kind, "cases": cases}));
}
