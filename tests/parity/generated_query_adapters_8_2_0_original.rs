//! Public generated request construction on the original, unchanged compiled model.
use domain::Q;
use serde_json::{Value as Json, json};
use teaql_core::{Expr, NamedExpr, SelectQuery};

fn record(values: &mut Vec<Json>, id: &str, query: &SelectQuery) {
    values.push(json!({"id": id, "query": format!("{query:?}")}));
}

fn main() {
    let mut values = Vec::new();
    record(&mut values, "default", Q::schools().query());
    record(&mut values, "minimal", Q::schools_minimal().query());
    let total = NamedExpr::new("rank_total", Expr::sum_expr(Expr::column("rank")));
    record(
        &mut values,
        "statistics",
        Q::schools()
            .group_by_name()
            .count_distinct_rank_as("unique_ranks")
            .add_aggregate(total)
            .having(Expr::lt("rank_total", 10))
            .having(Expr::lte("unique_ranks", 3))
            .add_order_by_descending("unique_ranks")
            .add_order_by_ascending("name")
            .query(),
    );
    record(&mut values, "foreign_key", Q::schools().count_distinct_platform().query());
    record(
        &mut values,
        "nullable",
        Q::schools()
            .count_distinct_optional_rank_as("optional_values")
            .count_distinct_payload_as("payload_values")
            .query(),
    );
    record(&mut values, "boolean", Q::specialists().count_distinct_active().query());
    record(
        &mut values,
        "gbk",
        Q::schools()
            .group_by_name()
            .count_as("schools")
            .add_order_by_ascending_using_gbk("name")
            .query(),
    );
    println!("{}", Json::Array(values));
}
