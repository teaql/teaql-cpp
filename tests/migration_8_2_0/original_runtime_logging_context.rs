use serde_json::{Value, json};
use std::collections::BTreeMap;
use std::io::{self, BufRead};
use std::sync::Arc;
use teaql_runtime::{RuntimeLogger, RuntimeLoggingOptions, UserContext};

fn logger(input: &Value) -> Result<RuntimeLogger, teaql_runtime::RuntimeLoggingError> {
    let mut environment = BTreeMap::new();
    environment.insert("TEAQL_LOG_ENDPOINT".into(), input["endpoint"].as_str().unwrap().to_owned());
    RuntimeLogger::new(RuntimeLoggingOptions { environment: Some(environment),
        log_format: input["format"].as_str().map(str::to_owned), ..Default::default() })
}

fn main() {
    let input: Value = serde_json::from_str(&io::stdin().lock().lines().next().unwrap().unwrap()).unwrap();
    let mut contexts = BTreeMap::<String, UserContext>::new();
    let mut loggers = BTreeMap::<String, Arc<RuntimeLogger>>::new();
    let mut steps = Vec::new();
    for action in input["actions"].as_array().unwrap() {
        let op = action["op"].as_str().unwrap();
        let hook = std::panic::take_hook();
        std::panic::set_hook(Box::new(|_| {}));
        let ok = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| -> bool {
            match op {
                "default" => { contexts.insert(action["id"].as_str().unwrap().into(), UserContext::new()); true }
                "logger" => match logger(action) {
                    Ok(logger) => { loggers.insert(action["id"].as_str().unwrap().into(), Arc::new(logger)); true }
                    Err(_) => false,
                },
                "injected" => { contexts.insert(action["id"].as_str().unwrap().into(),
                    UserContext::new_with_logger(loggers[action["logger"].as_str().unwrap()].clone())); true }
                "scoped" => match logger(action) {
                    Ok(logger) => { contexts.insert(action["id"].as_str().unwrap().into(),
                        UserContext::new_with_logger(Arc::new(logger))); true }
                    Err(_) => false,
                },
                "close" => contexts.remove(action["id"].as_str().unwrap()).is_some(),
                "env" => { unsafe {
                    if let Some(value) = action["value"].as_str() { std::env::set_var(action["name"].as_str().unwrap(), value); }
                    else { std::env::remove_var(action["name"].as_str().unwrap()); }
                } true }
                "cwd" => { let path = action["value"].as_str().unwrap();
                    std::fs::create_dir_all(path).unwrap(); std::env::set_current_dir(path).unwrap(); true }
                _ => panic!("Unknown admitted Context action"),
            }
        })).unwrap_or(false);
        std::panic::set_hook(hook);
        steps.push(json!({"op": op, "ok": ok}));
    }
    println!("TEAQL_PROBE_RESULT {}", json!({"steps": steps}));
}
