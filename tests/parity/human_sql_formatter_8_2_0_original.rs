use serde_json::{Value as Json, json};
use std::{
    io::{self, BufRead},
    time::{Duration, UNIX_EPOCH},
};
use teaql_core::{QueryRequestTraceNode, TraceKind, TraceNode};
use teaql_data_service::{SqlExecutionOutcome, SqlLogContext};
use teaql_runtime::log_formatter::{HumanReaderFormatter, LogFormatter};
use teaql_runtime::{SqlLogEntry, SqlLogOperation};

fn kind(value: &Json) -> TraceKind {
    match value.as_str().unwrap() {
        "Operation" => TraceKind::Operation,
        "Request" => TraceKind::Request,
        "Relation" => TraceKind::Relation,
        "Entity" => TraceKind::Entity,
        "Provider" => TraceKind::Provider,
        "Sql" => TraceKind::Sql,
        "Comment" => TraceKind::Comment,
        "Purpose" => TraceKind::Purpose,
        "AuditReason" => TraceKind::AuditReason,
        _ => panic!("Unknown canonical trace kind"),
    }
}

fn traces(value: &Json) -> Vec<TraceNode> {
    value
        .as_array()
        .unwrap()
        .iter()
        .map(|node| {
            TraceNode::typed(
                kind(&node["kind"]),
                node["entity"].as_str().unwrap(),
                node["id"].as_str().map(|value| value.parse().unwrap()),
                node["detail"].as_str().unwrap(),
            )
        })
        .collect()
}

fn evaluate(case: &Json) -> Json {
    let value = &case["input"];
    let caller = traces(&value["caller_trace"]);
    let entry = SqlLogEntry {
        log_context: SqlLogContext {
            execution_outcome: match value["outcome"].as_str() {
                Some("success") => Some(SqlExecutionOutcome::Success),
                Some("failure") => Some(SqlExecutionOutcome::Failure),
                Some("cancelled") => Some(SqlExecutionOutcome::Cancelled),
                _ => None,
            },
            request_trace_chain: vec![TraceNode::typed(
                TraceKind::Comment,
                "ignored_context",
                None,
                "CONTEXT_TRACE_MUST_NOT_RENDER",
            )],
            request_tree: value["request_tree"].as_array().map(|nodes| {
                nodes
                    .iter()
                    .map(|node| QueryRequestTraceNode {
                        id: node["id"].as_str().unwrap().parse().unwrap(),
                        parent_id: node["parent"].as_str().map(|value| value.parse().unwrap()),
                        kind: kind(&node["kind"]),
                        name: node["name"].as_str().unwrap().into(),
                        detail: node["detail"].as_str().unwrap().into(),
                        method: node["method"].as_str().map(str::to_owned),
                    })
                    .collect::<Vec<_>>()
                    .into()
            }),
            ..Default::default()
        },
        operation: match value["operation"].as_str().unwrap() {
            "Select" => SqlLogOperation::Select,
            "Insert" => SqlLogOperation::Insert,
            "Update" => SqlLogOperation::Update,
            "Delete" => SqlLogOperation::Delete,
            "Recover" => SqlLogOperation::Recover,
            _ => panic!("Unknown canonical SQL operation"),
        },
        comment: value["comment"].as_str().map(str::to_owned),
        purpose: value["purpose"].as_str().map(str::to_owned),
        audit_reason: value["audit_reason"].as_str().map(str::to_owned),
        trace_path: vec![TraceNode::typed(
            TraceKind::Provider,
            "ignored_path",
            None,
            "PATH_MUST_NOT_RENDER",
        )],
        trace_chain: traces(&value["business_trace"]),
        sql: "RAW_SQL_MUST_NOT_RENDER".into(),
        params: vec![],
        debug_sql: value["safe_sql"].as_str().unwrap().into(),
        pretty_sql: String::new(),
        started_at: UNIX_EPOCH,
        ended_at: UNIX_EPOCH,
        elapsed: Duration::new(
            value["elapsed"][0].as_str().unwrap().parse().unwrap(),
            value["elapsed"][1].as_str().unwrap().parse().unwrap(),
        ),
        result_count: None,
        result_type: None,
        affected_rows: None,
        result_summary: value["summary"].as_str().unwrap().into(),
    };
    let before = format!("{entry:?}|{caller:?}");
    let text = HumanReaderFormatter.format_sql_log(&caller, &entry);
    json!({"name":case["name"], "text":text,
        "source_intact": before == format!("{entry:?}|{caller:?}")})
}

fn main() {
    for line in io::stdin().lock().lines() {
        let case: Json = serde_json::from_str(&line.unwrap()).unwrap();
        println!("{}", evaluate(&case));
    }
}
