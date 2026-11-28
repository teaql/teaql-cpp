//! Public generated profile, nullable-field and relation traversal observations.
use domain::{E, School, Platform};
use serde_json::{json, Value as Json};
use std::collections::BTreeMap;
use teaql_core::{CompactRow, Entity, Value};
use teaql_core::eval_location::NotLoadedDiagnostic;

fn failed(id: &str, error: NotLoadedDiagnostic) -> Json {
    json!({"id": id, "ok": false, "value": Json::Null,
        "wire": error.to_wire(), "human": error.to_string()})
}
fn good(id: &str, value: Json) -> Json {
    json!({"id": id, "ok": true, "value": value, "wire": Json::Null, "human": Json::Null})
}
fn school(state: usize) -> School {
    let mut fields = BTreeMap::from([("id".into(), Value::U64(7)), ("version".into(), Value::I64(1))]);
    if state != 0 {
        fields.insert("optional_rank".into(), if state == 1 { Value::Null } else { Value::I64(9) });
    }
    if state == 1 { fields.insert("advisor".into(), Value::Null); }
    School::from_compact_row(CompactRow::from_map(fields)).unwrap()
}
fn main() {
    let mut cases = Vec::new();
    for (state, id) in [(0, "field/missing"), (1, "field/null"), (2, "field/value")] {
        let entity = school(state);
        cases.push(match E::school(&entity).get_optional_rank().try_eval() {
            Ok(value) => good(id, json!(value)), Err(error) => failed(id, error),
        });
    }
    let entity = school(0);
    cases.push(match E::school(&entity).get_platform().get_name().try_eval() {
        Ok(value) => good("forward/missing/name", json!(value)),
        Err(error) => failed("forward/missing/name", error),
    });
    let null_advisor = school(1);
    cases.push(match E::school(&null_advisor).get_advisor().try_eval() {
        Ok(value) => good("forward/null", json!(value.map(|v| v.id()))),
        Err(error) => failed("forward/null", error),
    });
    let platform = Platform::from_compact_row(CompactRow::from_map(BTreeMap::from([
        ("id".into(), Value::U64(1)), ("version".into(), Value::I64(1)),
    ]))).unwrap();
    cases.push(match E::platform(&platform).get_school_list().first().get_optional_rank().try_eval() {
        Ok(value) => good("list/missing/first/field", json!(value)),
        Err(error) => failed("list/missing/first/field", error),
    });
    println!("{}", json!({"profile": format!("{:?}", domain::generated_json_field_naming_profile()), "cases": cases}));
}
