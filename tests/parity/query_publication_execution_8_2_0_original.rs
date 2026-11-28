//! Public parent execution publication, including unpolled and failed operations.
use domain::Q;
use serde_json::{json, Value as Json};
use std::future::Future;
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::task::{Context, Poll, Waker};
use teaql_core::request::QuerySelection;

fn ready<F: Future>(future: F) -> F::Output {
    let mut future = std::pin::pin!(future);
    let mut context = Context::from_waker(Waker::noop());
    match future.as_mut().poll(&mut context) {
        Poll::Ready(value) => value,
        Poll::Pending => panic!("An unconfigured runtime must not wait on an external service"),
    }
}

fn record(values: &mut Vec<Json>, id: &str, selection: QuerySelection, outcome: &str) {
    values.push(json!({"id": id, "value": format!("{selection:?}"), "outcome": outcome}));
}

fn main() {
    let user_context = domain::ServiceRuntime::new();
    let mut values = Vec::new();
    {
        let mut source = Q::enrollments().aggregate_count("rows");
        let parent = source.roll_up_to_school().with_rank_is(2_i32)
            .comment("Execute a configured parent").limit(7)
            .purpose("Trace the executed parent");
        record(&mut values, "purpose_staged", source.clone().into(), "not_polled");
        let future = parent.execute_for_rows(&user_context);
        record(&mut values, "future_created", source.clone().into(), "not_polled");
        drop(future);
        record(&mut values, "future_dropped", source.into(), "dropped");
    }
    for entry in ["list", "rows", "count", "exists", "first", "one", "stream"] {
        let mut source = Q::enrollments().aggregate_count("rows");
        let parent = source.roll_up_to_school().with_rank_is(2_i32)
            .comment("Execute a configured parent").limit(7)
            .purpose("Trace the executed parent");
        let success = match entry {
            "list" => ready(parent.execute_for_list(&user_context)).is_ok(),
            "rows" => ready(parent.execute_for_rows(&user_context)).is_ok(),
            "count" => ready(parent.execute_for_count(&user_context)).is_ok(),
            "exists" => ready(parent.execute_for_exists(&user_context)).is_ok(),
            "first" => ready(parent.execute_for_first(&user_context)).is_ok(),
            "one" => ready(parent.execute_for_one(&user_context)).is_ok(),
            "stream" => ready(parent.execute_for_stream(&user_context)).is_ok(),
            _ => unreachable!(),
        };
        record(&mut values, &format!("executed_{entry}"), source.into(),
               if success { "ok" } else { "error" });
    }
    {
        let mut source = Q::enrollments().aggregate_count("rows");
        let parent = source.roll_up_to_school().comment("   ")
            .purpose("Reject an invalid comment before publication");
        record(&mut values, "invalid_comment_before", source.clone().into(), "not_polled");
        let failure = catch_unwind(AssertUnwindSafe(|| ready(parent.execute_for_rows(&user_context))));
        let message = match failure {
            Err(value) => value.downcast_ref::<&str>().map(|value| value.to_string())
                .or_else(|| value.downcast_ref::<String>().cloned()).expect("A textual source panic"),
            Ok(_) => panic!("A missing comment must fail before publication"),
        };
        record(&mut values, "invalid_comment_after", source.into(), &format!("panic:{message}"));
    }
    println!("{}", Json::Array(values));
}
