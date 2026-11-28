use serde_json::{Value as Json, json};
use std::{io::{self, BufRead}, time::{Duration, UNIX_EPOCH}};
use teaql_core::{Record, TraceKind, TraceNode, Value};
use teaql_data_service::{SqlExecutionOutcome, SqlLogContext, SqlParameterLogPolicy};
use teaql_runtime::{RawAuditEvent, SqlLogEntry, SqlLogOperation};
use teaql_runtime::log_formatter::LogManager;

fn environment(value: &Json) {
    for (key, value) in value.as_object().unwrap() {
        unsafe {
            if let Some(value) = value.as_str() {
                std::env::set_var(key, value);
            } else {
                std::env::remove_var(key);
            }
        }
    }
}

fn sql_entry(step: &Json) -> SqlLogEntry {
    let mut entry = SqlLogEntry {
        log_context: SqlLogContext {
            database_kind: Some("sqlite".into()), generated_sql: true,
            parameter_policies: vec![SqlParameterLogPolicy::Masked,
                SqlParameterLogPolicy::Credential, SqlParameterLogPolicy::Plain],
            execution_outcome: match step.get("outcome") {
                None => Some(SqlExecutionOutcome::Success),
                Some(value) => match value.as_str() {
                    Some("success") => Some(SqlExecutionOutcome::Success),
                    Some("failure") => Some(SqlExecutionOutcome::Failure),
                    Some("cancelled") => Some(SqlExecutionOutcome::Cancelled),
                    _ => None,
                },
            }, ..Default::default()
        },
        operation: SqlLogOperation::Update,
        comment: Some("change PRIVATE-BUSINESS PASSWORD-CANARY 7".into()),
        purpose: Some("verify standalone privacy".into()), audit_reason: None,
        trace_path: vec![TraceNode::typed(TraceKind::Sql, "sqlite", None, "physical path")],
        trace_chain: vec![TraceNode::typed(TraceKind::Request, "Order", None, "business path")],
        sql: "UPDATE orders SET name = ?, password = ? WHERE id = ?".into(),
        params: vec![Value::Text("PRIVATE-BUSINESS".into()), Value::Text("PASSWORD-CANARY".into()), Value::U64(7)],
        debug_sql: "UNTRUSTED PRIVATE-BUSINESS PASSWORD-CANARY".into(),
        pretty_sql: "UNTRUSTED PRIVATE-BUSINESS PASSWORD-CANARY".into(),
        started_at: UNIX_EPOCH, ended_at: UNIX_EPOCH, elapsed: Duration::from_nanos(1500),
        result_count: None, result_type: None, affected_rows: Some(1), result_summary: "1 rows affected".into(),
    };
    entry.log_context.intent_redactions.capture_target_id(&entry.params[2]);
    if step["invalid"] == true {
        entry.sql = "SELECT ?4".into();
    }
    entry
}

fn main() {
    // Observe initialization failure as a safe boolean, not a platform-specific
    // panic path or arbitrary application payload. Production remains unchanged.
    std::panic::set_hook(Box::new(|_| {}));
    let line = io::stdin().lock().lines().next().unwrap().unwrap();
    let input: Json = serde_json::from_str(&line).unwrap();
    environment(&input["env"]);
    let mut steps = vec![];
    let mut intact = true;
    for step in input["steps"].as_array().unwrap() {
        if let Some(delta) = step.get("env") {
            environment(delta);
        }
        let operation = step["op"].as_str().unwrap();
        let ok = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
            match operation {
                "config" => { let _ = LogManager::config(); }
                "block" => {
                    let path = step["path"].as_str().unwrap();
                    std::fs::remove_file(path).unwrap();
                    std::fs::create_dir(path).unwrap();
                }
                "sql" => {
                    let entry = sql_entry(step);
                    let before = format!("{entry:?}");
                    LogManager::write_sql_log(&entry.trace_path, &entry);
                    intact &= before == format!("{entry:?}");
                }
                "audit" => {
                    let mut event = RawAuditEvent::created("Order", Record::from([
                        ("id".into(), Value::U64(7)), ("name".into(), Value::Text("PRIVATE-AUDIT".into())),
                        ("password".into(), Value::Text("PASSWORD-CANARY".into())),
                    ]));
                    event.trace_chain.push(TraceNode::typed(TraceKind::AuditReason, "Order", Some(7),
                        "change PRIVATE-AUDIT PASSWORD-CANARY 7"));
                    let before = format!("{event:?}");
                    LogManager::write_audit_log(&event);
                    intact &= before == format!("{event:?}");
                }
                _ => panic!("Unknown admitted standalone operation"),
            }
        })).is_ok();
        steps.push(json!({"op": operation, "ok": ok}));
    }
    println!("TEAQL_PROBE_RESULT {}", json!({"steps": steps, "source_intact": intact}));
}
