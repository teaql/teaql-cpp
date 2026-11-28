//! Actual generated SQLite loading followed by strict model JSON and E reads.
use domain::{E, Q};
use serde_json::{json, Value as Json};
use std::future::Future;
use std::sync::{Arc, Mutex};
use std::task::{Context, Poll, Waker};
use teaql_core::eval_location::NotLoadedDiagnostic;
use teaql_core::Entity;

fn encoded<T: Entity>(user_context: &domain::ServiceRuntime, entity: &T) -> Json {
    match user_context.encode_entity_json(entity, domain::generated_json_field_naming_profile()) {
        Ok(text) => json!({"ok": true, "text": text, "value": serde_json::from_str::<Json>(&text).unwrap(),
            "wire": Json::Null, "human": Json::Null}),
        Err(error) => json!({"ok": false, "text": Json::Null, "value": Json::Null,
            "wire": error.to_wire(), "human": error.to_string()}),
    }
}

fn ready<F: Future>(future: F) -> F::Output {
    let mut future = std::pin::pin!(future);
    match future.as_mut().poll(&mut Context::from_waker(Waker::noop())) {
        Poll::Ready(value) => value,
        Poll::Pending => panic!("The local SQLite fixture must complete synchronously"),
    }
}
fn failed(error: NotLoadedDiagnostic) -> Json {
    json!({"ok": false, "value": Json::Null, "wire": error.to_wire(), "human": error.to_string()})
}
fn good(value: Json) -> Json {
    json!({"ok": true, "value": value, "wire": Json::Null, "human": Json::Null})
}
fn main() {
    let mut user_context = ready(domain::service_runtime(domain::ServiceRuntimeConfig {
        database_url: ":memory:".into(),
    })).unwrap();
    ready(user_context.ensure_schema()).unwrap();
    user_context.require_resource::<domain::DataServiceMutationExecutor>().unwrap().connection()
        .lock().unwrap().execute_batch(
            "UPDATE platform_data SET name='E platform' WHERE id=1;\
             INSERT INTO school_data(id,platform,name,rank,optional_rank,payload,advisor,version)\
             VALUES(11,1,'E school',7,NULL,NULL,NULL,1);"
        ).unwrap();
    let statements = Arc::new(Mutex::new(Vec::<String>::new()));
    let capture = statements.clone();
    let executor = user_context.require_resource::<domain::DataServiceExecutor>().unwrap().clone()
        .with_query_metadata_observer(Arc::new(move |metadata| {
            capture.lock().unwrap().push(metadata.parameterized_query.clone().unwrap());
        }));
    user_context.insert_resource(executor);
    let mut observations = Vec::new();
    for full in [false, true] {
        let school = if full {
            ready(Q::schools().select_platform_with(Q::platforms_minimal().select_name())
                .comment("Read a School with its selected Platform")
                .purpose("Verify generated E reads loaded relationships and NULL")
                .execute_for_one(&user_context)).unwrap().unwrap()
        } else {
            ready(Q::schools_minimal().comment("Read identity-only School")
                .purpose("Verify omitted fields remain NotLoaded")
                .execute_for_one(&user_context)).unwrap().unwrap()
        };
        let before = statements.lock().unwrap().len();
        let rank = match E::school(&school).get_rank().try_eval() {
            Ok(v) => good(json!(v)), Err(e) => failed(e),
        };
        let platform = match E::school(&school).get_platform().get_name().try_eval() {
            Ok(v) => good(json!(v)), Err(e) => failed(e),
        };
        let advisor = match E::school(&school).get_advisor().try_eval() {
            Ok(v) => good(json!(v.map(|entity| entity.id()))), Err(e) => failed(e),
        };
        let model_json = encoded(&user_context, &school);
        let after = statements.lock().unwrap().len();
        observations.push(json!({"id": if full { "school/enhanced" } else { "school/minimal" },
            "rank": rank, "platform": platform, "advisor": advisor,
            "sql": statements.lock().unwrap().clone(), "readStatements": after-before, "json": model_json}));
        statements.lock().unwrap().clear();
    }
    let platform = ready(Q::platforms_minimal().select_school_list_with(Q::schools_minimal().select_rank())
        .comment("Read Platform with selected School ranks")
        .purpose("Verify E list traversal preserves child load state")
        .execute_for_one(&user_context)).unwrap().unwrap();
    let before = statements.lock().unwrap().len();
    let size = match E::platform(&platform).get_school_list().size().try_eval() {
        Ok(v) => good(json!(v)), Err(e) => failed(e),
    };
    let rank = match E::platform(&platform).get_school_list().first().get_rank().try_eval() {
        Ok(v) => good(json!(v)), Err(e) => failed(e),
    };
    let name = match E::platform(&platform).get_school_list().first().get_name().try_eval() {
        Ok(v) => good(json!(v)), Err(e) => failed(e),
    };
    let model_json = encoded(&user_context, &platform);
    let after = statements.lock().unwrap().len();
    observations.push(json!({"id": "platform/list", "size": size, "rank": rank, "name": name,
        "sql": statements.lock().unwrap().clone(), "readStatements": after-before, "json": model_json}));
    println!("{}", Json::Array(observations));
}
