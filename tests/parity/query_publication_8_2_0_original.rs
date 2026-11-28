//! Public generated live roll-up snapshots, clone freezing and graph refusals.
use domain::Q;
use serde_json::{json, Value as Json};
use teaql_core::request::QuerySelection;

fn record(values: &mut Vec<Json>, id: &str, selection: QuerySelection) {
    values.push(json!({"id": id, "value": format!("{selection:?}")}));
}

fn main() {
    let mut values = Vec::new();
    record(&mut values, "ordinary", Q::enrollments().comment("Ordinary request").into());
    let mut source = Q::enrollments().aggregate_count("rows");
    let mut parent = source.roll_up_to_school();
    record(&mut values, "initial", source.clone().into());
    parent = parent.with_rank_is(2_i32).comment("Eligible schools");
    record(&mut values, "live_update", source.clone().into());
    let frozen = source.clone();
    parent = parent.limit(1).raw_sql_filter("id > 0");
    record(&mut values, "clone_frozen", frozen.clone().into());
    record(&mut values, "second_update", source.clone().into());
    let platform = parent.roll_up_to_platform().with_name_containing("edge");
    record(&mut values, "nested_update", source.clone().into());
    let statistical = source.roll_up_to_school_with(Q::schools().group_by_rank().aggregate_count("schools"));
    record(&mut values, "statistical_parent", source.clone().into());
    let mut rebound = frozen;
    let rebound_parent = rebound.roll_up_to_school_with(Q::schools().group_by_rank().aggregate_count("schools"));
    record(&mut values, "rebound_navigation", rebound.into());
    let mut protected = Q::enrollments().with_school_matching(Q::schools().with_rank_is(9_i32))
        .aggregate_count("rows");
    let protected_parent = protected.roll_up_to_school().with_rank_is(2_i32);
    let mut protected_frozen = protected.clone();
    let protected_rebound = protected_frozen.roll_up_to_school_with(Q::schools().group_by_rank().aggregate_count("schools"));
    record(&mut values, "business_filter_preserved", protected_frozen.into());
    let mut repeated = Q::enrollments().aggregate_count("rows");
    let same_parent = repeated.roll_up_to_school();
    let same_parent = repeated.roll_up_to_alternate_school_with(same_parent).with_rank_is(3_i32);
    record(&mut values, "repeated_target", repeated.into());

    drop((platform, statistical, rebound_parent, protected_parent, protected_rebound, same_parent));
    println!("{}", Json::Array(values));
}
