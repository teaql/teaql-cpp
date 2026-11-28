use serde_json::{Value, json};
use std::collections::BTreeMap;
use std::io::{self, BufRead};
use teaql_runtime::{RuntimeLogger, RuntimeLoggingOptions};

fn snapshot(logger: &RuntimeLogger) -> Value {
    json!({"name": logger.log_name, "format": logger.log_format, "path": logger.path,
           "max_size": logger.max_size, "max_files": logger.max_files})
}

fn run(input: &Value) -> Value {
    let options = RuntimeLoggingOptions {
        log_name: input["log_name"].as_str().map(str::to_owned),
        log_format: input["log_format"].as_str().map(str::to_owned),
        working_directory: input["working_directory"].as_str().map(Into::into),
        model_names: input["model_names"].as_array().map(|values| values.iter().map(|v| v.as_str().unwrap().to_owned()).collect()).unwrap_or_default(),
        environment: input["environment"].as_object().map(|values| values.iter().map(|(k, v)| (k.clone(), v.as_str().unwrap().to_owned())).collect::<BTreeMap<_, _>>()),
    };
    match RuntimeLogger::new(options) {
        Err(error) => json!({"ok": false, "error": error.to_string()}),
        Ok(mut logger) => {
            let initial = snapshot(&logger);
            let mut steps = Vec::new();
            for action in input["actions"].as_array().unwrap() {
                let op = action["op"].as_str().unwrap();
                let written = match op {
                    "name" => { logger.log_name = action["value"].as_str().unwrap().to_owned(); None }
                    "format" => { logger.log_format = action["value"].as_str().unwrap().to_owned(); None }
                    "path" => { logger.path = action["value"].as_str().map(Into::into); None }
                    "size" => { logger.max_size = action["value"].as_u64().unwrap(); None }
                    "files" => { logger.max_files = u32::try_from(action["value"].as_u64().unwrap()).unwrap(); None }
                    "write" => Some(logger.write(action["level"].as_str().unwrap_or("INFO"),
                        action["event"].as_str().unwrap_or("probe.event"),
                        action["message"].as_str().unwrap_or("Safe probe"),
                        action.get("fields").cloned().unwrap_or(Value::Null))),
                    "snapshot" => None,
                    _ => panic!("Unknown admitted action"),
                };
                let mut step = json!({"op": op, "snapshot": snapshot(&logger)});
                if let Some(value) = written { step["written"] = value.into(); }
                steps.push(step);
            }
            json!({"ok": true, "initial": initial, "steps": steps})
        }
    }
}

fn main() {
    let line = io::stdin().lock().lines().next().unwrap().unwrap();
    let input: Value = serde_json::from_str(&line).unwrap();
    let mut result = run(&input);
    result["root"] = std::env::current_dir().unwrap().to_str().unwrap().into();
    println!("TEAQL_PROBE_RESULT {result}");
}
