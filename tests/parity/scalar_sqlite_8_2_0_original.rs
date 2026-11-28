//! Actual locked builtin projections, field predicates, E and JSON on SQLite.
use domain::{E, Q, ScalarProbe, ScalarProbeRequest};
use serde_json::{json, Value as Json};
use std::{collections::BTreeMap, future::Future, sync::{Arc, Mutex}, task::{Context, Poll, Waker}};
use teaql_core::Entity;

fn ready<F: Future>(future: F) -> F::Output {
    let mut future = std::pin::pin!(future);
    match future.as_mut().poll(&mut Context::from_waker(Waker::noop())) {
        Poll::Ready(value) => value,
        Poll::Pending => panic!("The owned SQLite request must complete synchronously"),
    }
}

fn read(entity: &ScalarProbe, field: &str) -> Json {
    macro_rules! evaluate {
        ($getter:ident) => {
            match E::scalar_probe(entity).$getter().try_eval() {
                Ok(value) => json!({"ok": true, "value": value, "wire": Json::Null, "human": Json::Null}),
                Err(error) => json!({"ok": false, "value": Json::Null,
                    "wire": error.to_wire(), "human": error.to_string()}),
            }
        };
    }
    match field {
        "plain_text" => evaluate!(get_plain_text),
        "optional_plain_text" => evaluate!(get_optional_plain_text),
        "large_text" => evaluate!(get_large_text),
        "optional_large_text" => evaluate!(get_optional_large_text),
        "secret_text" => evaluate!(get_secret_text),
        "optional_secret_text" => evaluate!(get_optional_secret_text),
        "unique_text" => evaluate!(get_unique_text),
        "optional_unique_text" => evaluate!(get_optional_unique_text),
        "integer_value" => evaluate!(get_integer_value),
        "optional_integer_value" => evaluate!(get_optional_integer_value),
        "long_value" => evaluate!(get_long_value),
        "optional_long_value" => evaluate!(get_optional_long_value),
        "float_value" => evaluate!(get_float_value),
        "optional_float_value" => evaluate!(get_optional_float_value),
        "double_value" => evaluate!(get_double_value),
        "optional_double_value" => evaluate!(get_optional_double_value),
        "decimal_value" => evaluate!(get_decimal_value),
        "optional_decimal_value" => evaluate!(get_optional_decimal_value),
        "bool_value" => evaluate!(get_bool_value),
        "optional_bool_value" => evaluate!(get_optional_bool_value),
        "json_value" => evaluate!(get_json_value),
        "optional_json_value" => evaluate!(get_optional_json_value),
        "date_value" => evaluate!(get_date_value),
        "optional_date_value" => evaluate!(get_optional_date_value),
        "time_value" => evaluate!(get_time_value),
        "optional_time_value" => evaluate!(get_optional_time_value),
        "timestamp_value" => evaluate!(get_timestamp_value),
        "optional_timestamp_value" => evaluate!(get_optional_timestamp_value),
        "created_at" => evaluate!(get_created_at),
        "updated_at" => evaluate!(get_updated_at),
        _ => panic!("Unknown declared scalar field"),
    }
}

fn select(request: ScalarProbeRequest, field: &str) -> ScalarProbeRequest {
    match field {
        "plain_text" => request.select_plain_text(),
        "optional_plain_text" => request.select_optional_plain_text(),
        "large_text" => request.select_large_text(),
        "optional_large_text" => request.select_optional_large_text(),
        "secret_text" => request.select_secret_text(),
        "optional_secret_text" => request.select_optional_secret_text(),
        "unique_text" => request.select_unique_text(),
        "optional_unique_text" => request.select_optional_unique_text(),
        "integer_value" => request.select_integer_value(),
        "optional_integer_value" => request.select_optional_integer_value(),
        "long_value" => request.select_long_value(),
        "optional_long_value" => request.select_optional_long_value(),
        "float_value" => request.select_float_value(),
        "optional_float_value" => request.select_optional_float_value(),
        "double_value" => request.select_double_value(),
        "optional_double_value" => request.select_optional_double_value(),
        "decimal_value" => request.select_decimal_value(),
        "optional_decimal_value" => request.select_optional_decimal_value(),
        "bool_value" => request.select_bool_value(),
        "optional_bool_value" => request.select_optional_bool_value(),
        "json_value" => request.select_json_value(),
        "optional_json_value" => request.select_optional_json_value(),
        "date_value" => request.select_date_value(),
        "optional_date_value" => request.select_optional_date_value(),
        "time_value" => request.select_time_value(),
        "optional_time_value" => request.select_optional_time_value(),
        "timestamp_value" => request.select_timestamp_value(),
        "optional_timestamp_value" => request.select_optional_timestamp_value(),
        "created_at" => request.select_created_at(),
        "updated_at" => request.select_updated_at(),
        _ => panic!("Unknown declared projection"),
    }
}

fn filter(request: ScalarProbeRequest, case: &Json) -> ScalarProbeRequest {
    let value = case["value"].as_str().unwrap_or_default();
    match (case["field"].as_str().unwrap(), case["operation"].as_str().unwrap()) {
        (_, "projection") => request,
        ("plain_text", "is") => request.with_plain_text_is(value),
        ("plain_text", "is_not") => request.with_plain_text_is_not(value),
        ("plain_text", "containing") => request.with_plain_text_containing(value),
        ("plain_text", "starting_with") => request.with_plain_text_starting_with(value),
        ("plain_text", "ending_with") => request.with_plain_text_ending_with(value),
        ("plain_text", "not_containing") => request.with_plain_text_not_containing(value),
        ("plain_text", "not_starting_with") => request.with_plain_text_not_starting_with(value),
        ("plain_text", "not_ending_with") => request.with_plain_text_not_ending_with(value),
        ("plain_text", "sounding_like") => request.with_plain_text_sounding_like(value),
        ("large_text", "is") => request.with_large_text_is(value),
        ("large_text", "is_not") => request.with_large_text_is_not(value),
        ("large_text", "containing") => request.with_large_text_containing(value),
        ("large_text", "starting_with") => request.with_large_text_starting_with(value),
        ("large_text", "ending_with") => request.with_large_text_ending_with(value),
        ("secret_text", "is") => request.with_secret_text_is(value),
        ("secret_text", "is_not") => request.with_secret_text_is_not(value),
        ("secret_text", "containing") => request.with_secret_text_containing(value),
        ("secret_text", "starting_with") => request.with_secret_text_starting_with(value),
        ("secret_text", "ending_with") => request.with_secret_text_ending_with(value),
        ("unique_text", "is") => request.with_unique_text_is(value),
        ("unique_text", "is_not") => request.with_unique_text_is_not(value),
        ("unique_text", "containing") => request.with_unique_text_containing(value),
        ("unique_text", "starting_with") => request.with_unique_text_starting_with(value),
        ("unique_text", "ending_with") => request.with_unique_text_ending_with(value),
        ("unique_text", "not_containing") => request.with_unique_text_not_containing(value),
        ("unique_text", "not_starting_with") => request.with_unique_text_not_starting_with(value),
        ("unique_text", "not_ending_with") => request.with_unique_text_not_ending_with(value),
        ("unique_text", "sounding_like") => request.with_unique_text_sounding_like(value),
        ("optional_plain_text", "is_null") => request.with_optional_plain_text_is_null(),
        ("optional_plain_text", "is_not_null") => request.with_optional_plain_text_is_not_null(),
        ("optional_large_text", "is_null") => request.with_optional_large_text_is_null(),
        ("optional_large_text", "is_not_null") => request.with_optional_large_text_is_not_null(),
        ("optional_secret_text", "is_null") => request.with_optional_secret_text_is_null(),
        ("optional_secret_text", "is_not_null") => request.with_optional_secret_text_is_not_null(),
        ("optional_unique_text", "is_null") => request.with_optional_unique_text_is_null(),
        ("optional_unique_text", "is_not_null") => request.with_optional_unique_text_is_not_null(),
        _ => panic!("Unknown declared field predicate"),
    }
}

fn observe(case: &Json, sql: &str) -> Json {
    let mut user_context = ready(domain::service_runtime(domain::ServiceRuntimeConfig {
        database_url: ":memory:".into(),
    })).unwrap().with_active_root("Tenant", 1);
    user_context.require_resource::<domain::DataServiceMutationExecutor>().unwrap().connection()
        .lock().unwrap().execute_batch(sql).unwrap();
    user_context.enable_select_sql_log();
    let statements = Arc::new(Mutex::new(Vec::<Json>::new()));
    let capture = statements.clone();
    let executor = user_context.require_resource::<domain::DataServiceExecutor>().unwrap().clone()
        .with_query_metadata_observer(Arc::new(move |metadata| {
            capture.lock().unwrap().push(json!({"backend": metadata.backend,
                "sql": metadata.parameterized_query}));
        }));
    user_context.insert_resource(executor);
    let field = case["field"].as_str().unwrap();
    let mut request = Q::scalar_probes_minimal();
    if case["operation"] != "minimal" {
        request = filter(select(request, field), case);
    }
    let result = ready(request.order_by_id_asc()
        .comment("Read configured scalar fields")
        .purpose("Verify generated SQLite projections and field predicates")
        .execute_for_list(&user_context));
    let before = statements.lock().unwrap().len();
    let (rows, error) = match result {
        Err(error) => (vec![], Some(error.to_string())),
        Ok(rows) => (rows.iter().map(|entity| {
            let encoded = match user_context.encode_entity_json(entity, domain::generated_json_field_naming_profile()) {
                Ok(text) => json!({"ok": true, "value": serde_json::from_str::<Json>(&text).unwrap(),
                    "text": text, "wire": Json::Null, "human": Json::Null}),
                Err(error) => json!({"ok": false, "value": Json::Null, "text": Json::Null,
                    "wire": error.to_wire(), "human": error.to_string()}),
            };
            let values: BTreeMap<String, Json> = entity.clone().into_values().into_iter()
                .map(|(key, value)| (key, value.to_json_value())).collect();
            json!({"id": entity.id(), "version": entity.version(), "loaded": entity.is_loaded(field),
                "read": read(entity, field), "json": encoded, "values": values})
        }).collect::<Vec<_>>(), None),
    };
    let read_statements = statements.lock().unwrap().len() - before;
    let logs: Vec<_> = user_context.sql_logs().iter().map(|entry| json!({"sql": entry.sql,
        "comment": entry.comment, "purpose": entry.purpose,
        "params": entry.params.iter().map(|value| format!("{value:?}")).collect::<Vec<_>>()})).collect();
    let metadata = statements.lock().unwrap().clone();
    json!({"id": case["id"], "rows": rows, "error": error, "logs": logs,
        "metadata": metadata, "readStatements": read_statements})
}

fn main() {
    let input = include_str!(env!("TEAQL_GENERATED_JSON_CASES"));
    let corpus: Json = serde_json::from_str(input).unwrap();
    println!("{}", json!({"input": input, "cases": corpus["cases"].as_array().unwrap().iter()
        .map(|case| observe(case, corpus["sql"].as_str().unwrap())).collect::<Vec<_>>()}));
}
