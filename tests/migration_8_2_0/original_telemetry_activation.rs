use futures_util::{future::poll_fn, FutureExt};
use serde_json::{json, Value};
use std::{collections::BTreeMap, io::Read, panic::AssertUnwindSafe, sync::{Arc, Mutex}, task::Poll};
use teaql_runtime::{RuntimeAttributeValue, RuntimeOperation, RuntimeTelemetry, RuntimeTelemetryPropagationContext, RuntimeTelemetryScope};

#[derive(Default)]
struct State {
    active: bool,
    activations: usize,
    drops: usize,
    successes: usize,
    failures: usize,
    completion_attributes: usize,
    calls: Vec<bool>,
}
type Shared = Arc<Mutex<State>>;

struct Adapter { state: Shared, mode: String }
struct Scope { state: Shared, mode: String }
struct Propagation { state: Shared, mode: String }
struct Restore { state: Shared, previous: bool }
impl Drop for Restore {
    fn drop(&mut self) { self.state.lock().unwrap().active = self.previous; }
}
fn activate(state: &Shared, mode: &str, callback: &mut dyn FnMut()) {
    let previous = {
        let mut s = state.lock().unwrap();
        s.activations += 1;
        let previous = s.active;
        s.active = true;
        previous
    };
    let _restore = Restore { state: state.clone(), previous };
    if mode == "skip" { return; }
    if mode == "before" { panic!("private provider failure"); }
    if mode == "swallow" {
        let _ = std::panic::catch_unwind(AssertUnwindSafe(&mut *callback));
        return;
    }
    callback();
    if mode == "duplicate" || mode == "duplicate_after" { callback(); }
    if mode == "after" || mode == "duplicate_after" { panic!("private provider failure"); }
}
impl RuntimeTelemetry for Adapter {
    fn start(&self, _: RuntimeOperation) -> Box<dyn RuntimeTelemetryScope> {
        Box::new(Scope { state: self.state.clone(), mode: self.mode.clone() })
    }
    fn extract_context(&self, _: &BTreeMap<String, String>) -> Box<dyn RuntimeTelemetryPropagationContext> {
        Box::new(Propagation { state: self.state.clone(), mode: self.mode.clone() })
    }
}
impl RuntimeTelemetryScope for Scope {
    fn with_context(&self, callback: &mut dyn FnMut()) { activate(&self.state, &self.mode, callback); }
    fn correlation(&self) -> Option<teaql_data_service::statement_telemetry::SqlExecutionCorrelation> {
        Some(teaql_data_service::statement_telemetry::SqlExecutionCorrelation { trace_id: "physical".into(), span_id: "operation".into() })
    }
    fn success(&mut self, attributes: BTreeMap<String, RuntimeAttributeValue>) {
        let mut s = self.state.lock().unwrap(); s.successes += 1; s.completion_attributes = attributes.len();
    }
    fn failure(&mut self, _: &str) { self.state.lock().unwrap().failures += 1; }
    fn failure_with_attributes(&mut self, _: &str, attributes: BTreeMap<String, RuntimeAttributeValue>) {
        let mut s = self.state.lock().unwrap(); s.failures += 1; s.completion_attributes = attributes.len();
    }
}
impl Drop for Scope { fn drop(&mut self) { self.state.lock().unwrap().drops += 1; } }
impl RuntimeTelemetryPropagationContext for Propagation {
    fn with_context(&self, callback: &mut dyn FnMut()) { activate(&self.state, &self.mode, callback); }
}
impl Drop for Propagation { fn drop(&mut self) { self.state.lock().unwrap().drops += 1; } }
fn business(state: &Shared, fail: bool) -> i32 {
    let value = {
        let mut s = state.lock().unwrap(); let active = s.active; s.calls.push(active); 40 + s.calls.len() as i32
    };
    if fail { panic!("private business failure"); }
    value
}

#[tokio::main(flavor = "current_thread")]
async fn main() {
    std::panic::set_hook(Box::new(|_| {}));
    let mut text = String::new(); std::io::stdin().read_to_string(&mut text).unwrap();
    let input: Value = serde_json::from_str(&text).unwrap();
    let state = Shared::default();
    let telemetry: Arc<dyn RuntimeTelemetry> = Arc::new(Adapter { state: state.clone(), mode: input["mode"].as_str().unwrap().into() });
    let mut values = Vec::new(); let mut errors = Vec::new(); let correlation;
    if input["kind"] == "scope" {
        let scope = teaql_runtime::start_runtime_operation(&telemetry, RuntimeOperation::new("query", "Activation"));
        for fail in [input["business_failure"].as_bool().unwrap(), false] {
            let outcome = AssertUnwindSafe(scope.run(poll_fn(|_| Poll::Ready(business(&state, fail))))).catch_unwind().await;
            errors.push(outcome.is_err()); values.push(outcome.ok());
        }
        correlation = scope.correlation().is_some();
        let attributes = BTreeMap::from([("complete".into(), RuntimeAttributeValue::from(true))]);
        match input["completion"].as_str().unwrap() {
            "success" => scope.success(attributes),
            "failure" => scope.failure("validation"),
            _ => scope.failure_with_attributes("validation", attributes),
        }
        scope.success(BTreeMap::new()); scope.failure("late");
        let outcome = AssertUnwindSafe(scope.run(poll_fn(|_| Poll::Ready(business(&state, false))))).catch_unwind().await;
        errors.push(outcome.is_err()); values.push(outcome.ok());
        drop(scope);
    } else {
        let scope = teaql_runtime::extract_runtime_context(&telemetry, &BTreeMap::new());
        for fail in [input["business_failure"].as_bool().unwrap(), false] {
            let outcome = AssertUnwindSafe(scope.run(poll_fn(|_| Poll::Ready(business(&state, fail))))).catch_unwind().await;
            errors.push(outcome.is_err()); values.push(outcome.ok());
        }
        correlation = false;
        drop(scope);
    }
    let s = state.lock().unwrap();
    println!("{}", json!({"values":values,"errors":errors,"business_active":s.calls,"activations":s.activations,"drops":s.drops,"successes":s.successes,"failures":s.failures,"completion_attributes":s.completion_attributes,"correlation":correlation,"active_after":s.active}));
}
