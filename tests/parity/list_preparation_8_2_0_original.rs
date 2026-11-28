//! Complete public Core list preparation with independent nested populations.
use serde_json::{json, Value as Json};
use teaql_core::SelectQuery;

fn main() {
    let mut values = Vec::new();
    for ceiling in [10_000_u64, 20_000] {
        for outer in ["unlimited", "zero", "excess"] {
            for nested in ["unlimited", "zero", "ordinary", "excess"] {
                let grandchild = SelectQuery::new("Detail").hard_limit(1).limit(2);
                let mut child = SelectQuery::new("Line").hard_limit(20_000).offset(7)
                    .child_enhancement(grandchild);
                child = match nested {
                    "zero" => child.limit(0),
                    "ordinary" => child.limit(10_001),
                    "excess" => child.limit(30_000),
                    _ => child,
                };
                let mut query = SelectQuery::new("Order").hard_limit(ceiling).offset(2)
                    .relation("implicit").relation_query("lines", child.clone())
                    .child_enhancement(child.clone()).object_group_by("owner", "owner_id", child);
                query = match outer {
                    "zero" => query.limit(0),
                    "excess" => query.limit(ceiling + 1),
                    _ => query,
                };
                let before = format!("{query:?}");
                let id = format!("outer_{ceiling}/{outer}/nested_{nested}");
                let (value, error) = match query.clone().prepare_for_list() {
                    Ok(prepared) => (Some(format!("{prepared:?}")), None),
                    Err(error) => (None, Some(error)),
                };
                values.push(json!({"id": id, "before": before, "value": value,
                    "error": error, "source_unchanged": before == format!("{query:?}")}));
            }
        }
    }
    println!("{}", Json::Array(values));
}
