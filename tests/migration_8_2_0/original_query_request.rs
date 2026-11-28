use std::io::{self, BufRead};
use serde_json::{Value as Json, json};
use teaql_core::{QueryIntent, QueryOperation, QueryOperationKind, QueryRequestTraceNode, SelectQuery};
use teaql_data_service::QueryRequest;
use teaql_sql::{DatabaseKind, SqlDialect, quote_identifier_if_needed};
use teaql_core::{DataType, EntityDescriptor, Expr, PropertyDescriptor};

struct Dialect;
impl SqlDialect for Dialect {
    fn kind(&self) -> DatabaseKind { DatabaseKind::Sqlite }
    fn quote_ident(&self, name: &str) -> String { quote_identifier_if_needed(name, '"') }
    fn placeholder(&self, _: usize) -> String { "?".into() }
}

fn text<'a>(input: &'a Json, key: &str, fallback: &'a str) -> &'a str {
    input.get(key).and_then(Json::as_str).unwrap_or(fallback)
}

fn observe(input: &Json) -> Json {
    let comment = text(input, "comment", "Load schools");
    let purpose = text(input, "purpose", "Render dashboard");
    let intent = match QueryIntent::new(comment, purpose) {
        Ok(intent) => intent,
        Err(error) => return json!({"error": error.code()}),
    };
    let action = text(input, "action", "root");
    let kind = match text(input, "kind", "Aggregate") {
        "NamedCount" => QueryOperationKind::NamedCount,
        "Facet" => QueryOperationKind::Facet,
        "RelationCount" => QueryOperationKind::RelationCount,
        "RelationSelect" => QueryOperationKind::RelationSelect,
        "Aggregate" => QueryOperationKind::Aggregate,
        "Pagination" => QueryOperationKind::Pagination,
        _ => panic!("invalid corpus kind"),
    };
    let mut operation = match input.get("method").and_then(Json::as_str) {
        Some(method) => match std::panic::catch_unwind(|| QueryOperation::new(kind, method)) {
            Ok(operation) => operation,
            Err(_) => return json!({"error": "QUERY_OPERATION_INVALID"}),
        },
        None => QueryOperation::framework(kind),
    };
    if let Some(alias) = input.get("alias").and_then(Json::as_str) {
        operation = operation.with_alias(alias);
    }
    if let Some(relation) = input.get("relation").and_then(Json::as_str) {
        operation = operation.with_relation(relation);
    }
    let template = SelectQuery::new("School").comment("Template-local comment");
    let mut parent = QueryRequest::new(template.clone(), intent.clone());
    parent.capture_debug_query = input.get("debug").and_then(Json::as_bool).unwrap_or(false);
    parent.capture_execution_metadata = input.get("metadata").and_then(Json::as_bool).unwrap_or(true);
    let foreign = QueryRequest::new(template.clone(), intent);
    let mut child_body = SelectQuery::new("Kind");
    if let Some(comment) = input.get("local_comment").and_then(Json::as_str) {
        child_body = child_body.comment(comment);
    }
    let request = match action {
        "derive" | "recapture" => {
            let supplied = input.get("supplied_operation").and_then(Json::as_bool).unwrap_or(false);
            match parent.derive(child_body, "kind", supplied.then_some(operation)) {
                Ok(request) => if action == "recapture" {
                    QueryRequest::from_query(request.query.clone()).unwrap()
                } else { request },
                Err(error) => return json!({"error": error.code()}),
            }
        },
        "operation" => parent.derive_operation(child_body, operation),
        "rebind_intent" => QueryRequest::new(parent.query.clone(), QueryIntent::new("Replacement intent", purpose).unwrap()),
        "root" => parent.clone(),
        _ => panic!("invalid corpus action"),
    };
    let own = request.with_query(request.query.clone().limit(7)).unwrap();
    let recaptured = QueryRequest::from_query(request.query.clone()).unwrap();
    let descriptor = EntityDescriptor::new("School").property(PropertyDescriptor::new("id", DataType::I64).id());
    let child_descriptor = EntityDescriptor::new(request.query.entity.clone()).property(PropertyDescriptor::new("id", DataType::I64).id());
    let body = parent.query.clone().project("id").filter(Expr::in_subquery(
        "id", child_descriptor, request.query.clone().project("id"), "id"));
    let log = Dialect.compile_select(&descriptor, &body).unwrap().log_context;
    let chain = request.business_trace_chain().into_iter().map(|node| json!({
        "kind": format!("{:?}", node.kind), "name": node.entity_type, "detail": node.comment
    })).collect::<Vec<_>>();
    json!({
        "comment": request.comment(), "purpose": request.purpose(),
        "body_comment": request.query.comment, "body_purpose": request.query.purpose,
        "scope_comment": request.request_scope().comment(), "scope_name": request.request_scope().request_name(),
        "scope_debug": format!("{:?}", request.request_scope()),
        "root_matches": request.request_scope().root_request() == &parent.request_scope(),
        "own_replacement_same_scope": own.request_scope() == request.request_scope(),
        "recapture_same_scope": recaptured.request_scope() == request.request_scope(),
        "foreign_rejected": request.with_query(foreign.query).is_err(),
        "template_unbound": template.request_scope().is_none() && template.purpose.is_none(),
        "diagnostic_relations": request.trace_chain.iter().filter(|n| n.kind == teaql_core::TraceKind::Relation).count(),
        "debug": request.capture_debug_query, "metadata": request.capture_execution_metadata,
        "chain": chain,
        "tree": log.request_tree.as_deref().map(QueryRequestTraceNode::to_json_value),
    })
}

fn main() {
    std::panic::set_hook(Box::new(|_| {}));
    for line in io::stdin().lock().lines() {
        let input: Json = serde_json::from_str(&line.unwrap()).unwrap();
        println!("{}", observe(&input));
    }
}
