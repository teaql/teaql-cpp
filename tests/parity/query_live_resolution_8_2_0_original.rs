//! Actual SQLite observation of live targets changed between creation and polling.
use domain::Q;
use serde_json::{json, Value as Json};
use std::future::Future;
use std::sync::{Arc, Mutex};
use std::task::{Context, Poll, Waker};

fn ready<F: Future>(future: F) -> F::Output {
    let mut future = std::pin::pin!(future);
    match future.as_mut().poll(&mut Context::from_waker(Waker::noop())) {
        Poll::Ready(value) => value,
        Poll::Pending => panic!("The local SQLite fixture must complete without an external scheduler"),
    }
}

fn main() {
    let mut observations = Vec::new();
    for changed in [false, true] {
        let mut user_context = ready(domain::service_runtime(domain::ServiceRuntimeConfig {
            database_url: ":memory:".to_string(),
        })).expect("Prepare the actual generated SQLite runtime");
        ready(user_context.ensure_schema()).expect("Initialize schema and generated roots");
        user_context.require_resource::<domain::DataServiceMutationExecutor>().unwrap()
            .connection().lock().unwrap().execute_batch(
                "INSERT OR IGNORE INTO platform_data(id,name,version) VALUES(1,'fixture',1);\
                 INSERT INTO school_data(id,platform,name,rank,optional_rank,payload,advisor,version) \
                 VALUES(11,1,'excluded',1,NULL,NULL,NULL,1),\
                 (21,1,'included',2,NULL,NULL,NULL,1);\
                 INSERT INTO enrollment_data(id,school,note,version) \
                 VALUES(101,21,'first',1),(102,11,'second',1),(103,21,'third',1);"
            ).unwrap();
        let statements = Arc::new(Mutex::new(Vec::<String>::new()));
        let capture = statements.clone();
        let executor = user_context.require_resource::<domain::DataServiceExecutor>().unwrap()
            .clone().with_query_metadata_observer(Arc::new(move |metadata| {
                capture.lock().unwrap().push(metadata.parameterized_query.clone()
                    .expect("Retain every actual query statement"));
            }));
        user_context.insert_resource(executor);
        let mut source = Q::enrollments().aggregate_count("rows");
        let mut parent = source.roll_up_to_school().with_rank_is(2_i32);
        let future = source.comment("Read the live school population")
            .purpose("Resolve linked targets when execution begins").execute_for_rows(&user_context);
        let before_poll_statements = statements.lock().unwrap().len();
        if changed {
            parent = parent.with_rank_is(9_i32);
        }
        let rows = ready(future).expect("Execute the actual generated query");
        let counts = rows.iter().map(|row| row.get("rows").and_then(|value| value.try_u64())
            .expect("An exact scalar count")).collect::<Vec<_>>();
        observations.push(json!({"id": if changed { "changed_before_poll" } else { "unchanged_target" },
            "before_poll_statements": before_poll_statements, "counts": counts,
            "sql": statements.lock().unwrap().clone()}));
        drop(parent);
    }
    println!("{}", Json::Array(observations));
}
