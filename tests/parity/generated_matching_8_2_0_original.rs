//! The unchanged original Core helper and generated leaf/family matching APIs.
use domain::Q;
use serde_json::{Value as Json, json};
use teaql_core::{Expr, NamedExpr};

fn helper(values: &mut Vec<Json>, id: &str, filter: Option<Expr>) {
    let actual = teaql_core::request::criteria_alternatives_excluding_version(filter);
    values.push(json!({"id":id, "value":actual.map(|expression| format!("{expression:?}"))}));
}

fn main() {
    let mut values = Vec::new();
    helper(&mut values, "absent", None);
    helper(&mut values, "version", Some(Expr::gt("version", 0_i64)));
    helper(&mut values, "version_between", Some(Expr::between("version", 1, 5)));
    helper(&mut values, "version_null", Some(Expr::is_null("version")));
    helper(&mut values, "version_not_null", Some(Expr::is_not_null("version")));
    helper(&mut values, "ordinary", Some(Expr::eq("name", "plain")));
    helper(&mut values, "empty_and", Some(Expr::And(vec![])));
    helper(&mut values, "top_alternatives", Some(Expr::And(vec![
        Expr::gt("version", 0_i64), Expr::eq("name", "first"), Expr::gt("rank", 2),
    ])));
    helper(&mut values, "nested_and", Some(Expr::And(vec![
        Expr::And(vec![Expr::gt("version", 0_i64), Expr::eq("name", "nested")]),
        Expr::eq("name", "outer"),
    ])));
    helper(&mut values, "nested_or", Some(Expr::Or(vec![
        Expr::gt("version", 0_i64), Expr::eq("name", "nested"),
    ])));
    helper(&mut values, "version_identity", Some(Expr::binary(
        Expr::identity(Expr::column("version")), teaql_core::BinaryOp::Gt, Expr::value(0_i64),
    )));
    helper(&mut values, "reversed_version", Some(Expr::binary(
        Expr::value(0_i64), teaql_core::BinaryOp::Lt, Expr::column("version"),
    )));
    helper(&mut values, "case_sensitive", Some(Expr::gt("Version", 0_i64)));
    let child = Q::enrollments().with_note_containing("alternative").and_filter(Expr::gt("id", 10_i64))
        .page_offset(1, 2).order_by_id_desc();
    let parent = Q::enrollments().with_note_containing("parent").matching_any_of(child.clone());
    values.push(json!({"id":"leaf_criteria", "value":format!("{:?}", parent.query())}));
    let parent = Q::enrollments().with_note_containing("parent").matching_ids_of(child);
    values.push(json!({"id":"leaf_ids", "value":format!("{:?}", parent.query())}));
    let parent = Q::enrollments().with_note_containing("parent").matching_any_of(
        Q::enrollments().group_by_note().count_as("rows").having(Expr::gt("rows", 1_i64))
            .add_aggregate(NamedExpr::new("counted", Expr::count_all())),
    );
    values.push(json!({"id":"leaf_ignores_noncriteria", "value":format!("{:?}", parent.query())}));
    let parent = Q::schools().matching_ids_of(Q::academies().with_campus_code_is("lab").limit(2));
    values.push(json!({"id":"family_ids", "value":format!("{:?}", parent.query())}));
    let parent = Q::schools().matching_any_of([
        domain::SchoolMatchingRequest::from(Q::academies().with_campus_code_is("lab")),
        domain::SchoolMatchingRequest::from(Q::research_academies().with_name_containing("research")),
    ]);
    values.push(json!({"id":"family_alternatives", "value":format!("{:?}", parent.query())}));
    println!("{}", Json::Array(values));
}
