use serde_json::{Value, json};
use teaql_runtime::{RuntimeLogger, RuntimeLoggingOptions, parse_log_size};
use std::collections::BTreeMap;
use std::io::{self, BufRead};

fn options(input: &Value) -> RuntimeLoggingOptions {
    RuntimeLoggingOptions {
        log_name: input["log_name"].as_str().map(str::to_owned),
        log_format: input["log_format"].as_str().map(str::to_owned),
        working_directory: input["working_directory"].as_str().map(Into::into),
        model_names: input["model_names"].as_array().map(|values| {
            values.iter().map(|value| value.as_str().unwrap().to_owned()).collect()
        }).unwrap_or_default(),
        environment: input["environment"].as_object().map(|values| {
            values.iter().map(|(key, value)| (key.clone(), value.as_str().unwrap().to_owned()))
                .collect::<BTreeMap<_, _>>()
        }),
    }
}

fn run(input: &Value) -> Value {
    if input["mode"] == "size" {
        return match parse_log_size(input["value"].as_str().unwrap()) {
            Ok(value) => json!({"ok": true, "value": value}),
            Err(_) => json!({"ok": false}),
        };
    }
    match RuntimeLogger::new(options(input)) {
        Err(error) => json!({"ok": false, "error": error.to_string()}),
        Ok(logger) => {
            let writes = input["writes"].as_array().map(|writes| {
                writes.iter().map(|write| logger.write(
                    write["level"].as_str().unwrap_or("INFO"),
                    write["event"].as_str().unwrap_or("probe.event"),
                    write["message"].as_str().unwrap_or("Safe probe"),
                    write.get("fields").cloned().unwrap_or(Value::Null),
                )).collect::<Vec<_>>()
            }).unwrap_or_default();
            json!({"ok": true, "name": logger.log_name, "format": logger.log_format,
                "path": logger.path, "max_size": logger.max_size, "max_files": logger.max_files,
                "writes": writes})
        }
    }
}

fn main() {
    let line = io::stdin().lock().lines().next().unwrap().unwrap();
    let input: Value = serde_json::from_str(&line).unwrap();
    println!("TEAQL_PROBE_RESULT {}", run(&input));
}
