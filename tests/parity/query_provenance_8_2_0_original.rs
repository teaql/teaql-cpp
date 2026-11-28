use std::{hash::{Hash, Hasher}, io::{self, BufRead}};
use serde_json::{Value as Json, json};
use teaql_core::*;

struct RootRef { entity_type: String, id: u64 }
struct Context { user: Option<String>, root: Option<RootRef> }
impl Context {
    fn user_identifier(&self) -> Option<&str> { self.user.as_deref() }
    fn active_root_ref(&self) -> Option<&RootRef> { self.root.as_ref() }
}
struct Metadata { context: Context }
struct Service { metadata: Metadata }
struct KeyRepo { data_service: Service }
// Complete unchanged private functions/methods, extracted with source-bound markers.
include!("original_query_keys.rs");

fn navigate(query: SelectQuery) -> SelectQuery {
    let descriptor = EntityDescriptor::new("School")
        .property(PropertyDescriptor::new("id", DataType::U64).id());
    match request::rollup_navigation_membership("kind", "kind_id", descriptor, query) {
        Expr::SubQuery { query, .. } => *query,
        _ => panic!("navigation constructor did not create membership"),
    }
}

fn observe(input: &Json) -> Json {
    let root = QueryRequestScope::root("School", QueryIntent::new("Load schools", "Render dashboard").unwrap());
    let child = root.derive_child("Kind", Some("Local child")).unwrap();
    let sibling = root.derive_child("Kind", Some("Local child")).unwrap();
    let scope = match input["scope"].as_str().unwrap() {
        "none" => None, "root" => Some(root.clone()), "child" => Some(child), "sibling" => Some(sibling),
        _ => panic!("invalid scope"),
    };
    let mut query = SelectQuery::new("School").limit(7).offset(input["offset"].as_u64().unwrap());
    if let Some(scope) = scope.clone() { query = query.with_request_scope(scope); }
    if input["navigation"] == true { query = navigate(query); }
    match input["shape"].as_str().unwrap() {
        "plain" => {},
        "expression" => {
            let predicate = Expr::eq("name", "Café 学校\n\"");
            query = query.filter(Expr::And(vec![predicate.clone(), Expr::And(vec![predicate,
                Expr::binary(Expr::column("id"), BinaryOp::In, Expr::value(Value::List(vec![
                    Value::U64(u64::MAX), Value::I64(i64::MIN), Value::U64(0), Value::U64(0)])))])]))
                .project_expr("identity", Expr::identity(Expr::column("name")))
                .project_expr("unique", Expr::count_distinct(Expr::column("id")))
                .aggregate(Aggregate::count_distinct("name", "unique_names"))
                .having(Expr::gt("unique", 0_i64)).order_by(OrderBy::expr(Expr::column("id"), SortDirection::Desc));
        },
        "nested" | "facets" => {
            let nested = navigate(SelectQuery::new("Kind").with_request_scope(root.clone())
                .comment("Nested note").stream(3).enable_aggregation_cache_for(91));
            if input["shape"] == "nested" {
                let descriptor = EntityDescriptor::new("Kind").property(PropertyDescriptor::new("id", DataType::U64).id());
                query = query.filter(Expr::in_subquery("kind_id", descriptor, nested.clone(), "id"))
                    .relation_query("kind", nested.clone()).object_group_by("kind", "kind_id", nested.clone())
                    .child_enhancement(nested);
            } else {
                query.facets.push(request::FacetRequest::new("names", "kind", nested.clone(), true)
                    .with_operation(QueryOperation::new(QueryOperationKind::Facet, "selectNames").with_alias("private alias")));
                query.relation_aggregates.push(RelationAggregate::new("kind", "metric", nested, true));
            }
        },
        "dynamic_all" | "dynamic_fields" => {
            query.dynamic_property_definitions = Some(dynamic_properties::DynamicPropertyDefinitions::new([
                ("_a".to_owned(), DataType::Json), ("_z".to_owned(), DataType::Binary)]).unwrap());
            query = query.select_dynamic_fields(if input["shape"] == "dynamic_all" {
                dynamic_fields::DynamicFieldSelection::All
            } else { dynamic_fields::DynamicFieldSelection::fields([
                ("score".to_owned(), DataType::I64), ("color".to_owned(), DataType::Text)]).unwrap() });
        },
        _ => panic!("invalid shape"),
    }
    let before = format!("{query:?}");
    let copied = query.clone();
    let same_scope = scope.as_ref().is_some_and(|scope| copied.request_scope() == Some(scope));
    let unrelated = root.derive_child("Kind", Some("Local child")).unwrap();
    let sibling_same_scope = query.request_scope() == Some(&unrelated);
    if input["clear"] == true { query.clear_request_scope(); }
    let repo = KeyRepo { data_service: Service { metadata: Metadata { context: Context {
        user: input["user"].as_str().map(str::to_owned),
        root: input["root"].as_object().map(|_| RootRef {
            entity_type: input["root"]["entity_type"].as_str().unwrap().into(),
            id: input["root"]["id"].as_u64().unwrap(),
        }),
    } } } };
    let namespace = input["namespace"].as_str().unwrap();
    json!({"id":input["id"], "debug":format!("{query:?}"), "pretty":format!("{query:#?}"),
        "hex":format!("{query:#x?}"), "canonical":format!("{:?}", canonical_aggregation_query(&query)),
        "aggregation":aggregation_cache_key("cache", namespace, &query),
        "continuous":repo.continuous_page_query_key(&query, namespace),
        "id_set":repo.id_set_query_key(&query, namespace), "before_clear":before,
        "copy_before_clear":format!("{copied:?}"), "same_scope":same_scope,
        "sibling_same_scope":sibling_same_scope})
}

pub(super) fn main() {
    for line in io::stdin().lock().lines() {
        let input: Json = serde_json::from_str(&line.unwrap()).unwrap();
        println!("{}", observe(&input));
    }
}
