//! Real generated SQLite readonly identities, projections and child enhancements.
use domain::Q;
use serde_json::{json, Value as Json};
use std::future::Future;
use std::sync::{Arc, Mutex};
use std::task::{Context, Poll, Waker};
use teaql_core::{Entity, SmartList};

fn ready<F: Future>(future: F) -> F::Output {
    let mut future = std::pin::pin!(future);
    match future.as_mut().poll(&mut Context::from_waker(Waker::noop())) {
        Poll::Ready(value) => value,
        Poll::Pending => panic!("The local SQLite fixture must complete without an external scheduler"),
    }
}

fn record<T: Entity + Clone>(values: &mut Vec<Json>, id: &str, rows: &SmartList<T>,
                            statements: &Arc<Mutex<Vec<String>>>) {
    let rows = rows.iter().map(|entity| {
        let presentation = entity.clone().into_json();
        json!({"id": entity.clone().into_values().get("id").and_then(|value| value.try_u64()).unwrap(),
            "static_type": T::ENTITY_NAME, "runtime_type": entity.runtime_type(),
            "type_property": entity.has_dynamic_property("_type_"),
            "mutation_has_type": entity.clone().into_values().get("_type_").is_some(),
            "name_present": presentation.get("name").is_some(),
            "name": presentation.get("name").cloned().unwrap_or(Json::Null),
            "json_type": presentation.get("_type_").cloned().unwrap_or(Json::Null),
            "type_group": presentation.get("_type_group_").cloned().unwrap_or(Json::Null)})
    }).collect::<Vec<_>>();
    values.push(json!({"id": id, "rows": rows, "error": Json::Null,
        "sql": statements.lock().unwrap().clone()}));
    statements.lock().unwrap().clear();
}

fn main() {
    let mut user_context = ready(domain::service_runtime(domain::ServiceRuntimeConfig {
        database_url: ":memory:".to_string(),
    })).expect("Prepare the actual generated SQLite runtime");
    ready(user_context.ensure_schema()).expect("Initialize schema and generated roots");
    user_context.require_resource::<domain::DataServiceMutationExecutor>().unwrap()
        .connection().lock().unwrap().execute_batch(
            "INSERT OR IGNORE INTO platform_data(id,name,version) VALUES(1,'fixture',1);\
             INSERT INTO school_data(id,platform,name,rank,optional_rank,payload,advisor,version) \
             VALUES(11,1,'base',1,NULL,NULL,NULL,1),\
             (21,1,'academy',2,NULL,NULL,NULL,1),(22,1,'research',3,NULL,NULL,NULL,1);\
             INSERT INTO academy_data(id,campus_code) VALUES(21,'lab'),(22,'lab');\
             INSERT INTO research_academy_data(id,budget) VALUES(22,'12.50');"
        ).unwrap();
    let statements = Arc::new(Mutex::new(Vec::<String>::new()));
    let capture = statements.clone();
    let executor = user_context.require_resource::<domain::DataServiceExecutor>().unwrap()
        .clone().with_query_metadata_observer(Arc::new(move |metadata| {
            capture.lock().unwrap().push(metadata.parameterized_query.clone()
                .expect("Retain every actual query statement"));
        }));
    user_context.insert_resource(executor);
    let mut values = Vec::new();
    macro_rules! observe {
        ($id:literal, $query:expr) => {{
            let result = ready($query.order_by_id_asc()
                .comment("Read generated readonly inheritance views")
                .purpose("Qualify model, subtype and projection boundaries")
                .execute_for_list(&user_context));
            match result {
                Ok(rows) => record(&mut values, $id, &rows, &statements),
                Err(error) => {
                    values.push(json!({"id": $id, "rows": Json::Null,
                        "error": format!("{error:?}"), "sql": statements.lock().unwrap().clone()}));
                    statements.lock().unwrap().clear();
                },
            }
        }};
    }
    observe!("root_full", Q::schools());
    observe!("root_minimal", Q::schools_minimal().select_name());
    observe!("root_id_only", Q::schools_minimal());
    observe!("root_children", Q::schools_with_children());
    observe!("root_type_group", Q::schools_minimal().select_name().with_type_group());
    observe!("child_full", Q::academies());
    observe!("child_children", Q::academies_with_children());
    observe!("deep_full", Q::research_academies());
    println!("{}", Json::Array(values));
}
