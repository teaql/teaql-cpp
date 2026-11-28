//! Complete public request state, options, pagination and consuming conversion.
use domain::Q;
use serde_json::{json, Value as Json};
use teaql_core::request::QuerySelection;

fn record<T>(values: &mut Vec<Json>, id: &str, request: domain::EnrollmentRequest<T>) {
    let core = format!("{:?}", request.query());
    let options = format!("{:?}", request.query_options());
    let selection = format!("{:?}", QuerySelection::from(request.clone()));
    let converted = format!("{:?}", request.into_query());
    values.push(json!({"id": id, "value": format!(
        "core: {core}\noptions: {options}\nselection: {selection}\nconverted: {converted}"
    )}));
}

fn main() {
    let mut values = Vec::new();
    record(&mut values, "default", Q::enrollments());
    record(&mut values, "comment", Q::enrollments().comment("first").comment("last"));
    record(&mut values, "raw_sql", Q::enrollments().raw_sql("SELECT id FROM enrollment_data"));
    record(&mut values, "raw_filters", Q::enrollments().raw_sql_filter("id > 1").raw_sql_filter("id < 9"));
    record(&mut values, "property", Q::enrollments().create_property_as("calculated", "7"));
    record(&mut values, "count", Q::enrollments().count());
    record(&mut values, "named_count", Q::enrollments().count_as("business_total"));
    record(&mut values, "aggregate_count", Q::enrollments().aggregate_count("rows"));
    record(&mut values, "page_zero", Q::enrollments().page_number(0, 3));
    record(&mut values, "page_number", Q::enrollments().page_number(3, 4));
    record(&mut values, "page_overflow", Q::enrollments().page_number(u64::MAX, u64::MAX));
    record(&mut values, "page_aliases", Q::enrollments().limit(7).offset_only(2).page_default(2));
    record(&mut values, "unlimited", Q::enrollments().page_offset(2, 3).unlimited());
    record(&mut values, "continuous", Q::enrollments().optimize_for_continuous_page_fetch()
        .optimize_for_continuous_page_fetch_with("board", 37));
    record(&mut values, "id_set", Q::enrollments().optimize_pagination_with_id_set()
        .optimize_pagination_with_id_set_config("board", 37, 123));
    record(&mut values, "stream", Q::enrollments().stream(3).top_n_probe_parent_threshold(0));
    record(&mut values, "relation", Q::enrollments().select_school_with(
        Q::schools().with_name_containing("parent").comment("related").limit(2)));
    record(&mut values, "relation_filter", Q::enrollments().with_school_matching(
        Q::schools().with_name_containing("parent").comment("related").limit(2)));
    record(&mut values, "facet", Q::enrollments().facet_by_school_as(
        "choices", Q::schools().with_name_containing("parent").comment("related").limit(2)));
    record(&mut values, "enhance", Q::enrollments().enhance_child(
        Q::schools().with_name_containing("parent").comment("related").limit(2)));
    println!("{}", Json::Array(values));
}
