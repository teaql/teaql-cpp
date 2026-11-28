//! Public original generated terminals; no private path or source patching.
use domain::{E, School, SchoolExpression, SchoolListExpression, ValueExpression};
use serde_json::{json, Value as Json};
use std::collections::BTreeMap;
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::sync::Arc;
use teaql_core::{CompactRow, Entity, SmartList, Value};
use teaql_core::eval::EvalResult;
use teaql_core::eval_location::NotLoadedDiagnostic;

fn caught(f: impl FnOnce() -> Json) -> Json {
    match catch_unwind(AssertUnwindSafe(f)) {
        Ok(value) => json!({"value": value, "error": Json::Null}),
        Err(error) => {
            let text = error.downcast_ref::<String>().map(String::as_str)
                .or_else(|| error.downcast_ref::<&str>().copied()).expect("String panic payload");
            json!({"value": Json::Null, "error": text})
        }
    }
}
fn diagnostic(error: NotLoadedDiagnostic) -> Json {
    json!({"ok": false, "value": Json::Null, "wire": error.to_wire(), "human": error.to_string()})
}
fn good(value: Json) -> Json {
    json!({"ok": true, "value": value, "wire": Json::Null, "human": Json::Null})
}
fn number<'a>(values: &mut Vec<Json>, id: &str, make: impl Fn() -> ValueExpression<'a, i64>) {
    let result = match make().try_eval() { Ok(value) => good(json!(value)), Err(error) => diagnostic(error) };
    let mut terminals = Vec::new();
    for call in ["eval()", "unwrap()", "or_if_null(<fallback>)", "or_else_if_null(<fallback>)", "or_default_if_null()"] {
        let mut callbacks = 0;
        let outcome = caught(|| match call {
            "eval()" => json!(make().eval()),
            "unwrap()" => json!(make().unwrap()),
            "or_if_null(<fallback>)" => json!(make().or_if_null(9)),
            "or_else_if_null(<fallback>)" => json!(make().or_else_if_null(|| { callbacks += 1; 9 })),
            "or_default_if_null()" => json!(make().or_default_if_null()),
            _ => unreachable!(),
        });
        terminals.push(json!({"call": call, "callbacks": callbacks, "outcome": outcome}));
    }
    values.push(json!({"id": id, "try": result, "terminals": terminals}));
}
fn entity<'a>(values: &mut Vec<Json>, id: &str, make: impl Fn() -> SchoolExpression<'a>) {
    let result = match make().try_eval() {
        Ok(value) => good(json!(value.map(|v| v.id()))), Err(error) => diagnostic(error),
    };
    values.push(json!({"id": id, "try": result,
        "eval": caught(|| json!(make().eval().map(|v| v.id()))),
        "unwrap": caught(|| json!(make().unwrap().id()))}));
}
fn list<'a>(values: &mut Vec<Json>, id: &str, make: impl Fn() -> SchoolListExpression<'a>) {
    let result = match make().try_eval() {
        Ok(value) => good(json!(value.map(|v| v.len()))), Err(error) => diagnostic(error),
    };
    let size = match make().size().try_eval() {
        Ok(value) => good(json!(value)), Err(error) => diagnostic(error),
    };
    values.push(json!({"id": id, "try": result, "size": size,
        "eval": caught(|| json!(make().eval().map(|v| v.len()))),
        "unwrap": caught(|| json!(make().unwrap().len()))}));
    number(values, &format!("{id}/first/rank"), || make().first().get_rank());
    number(values, &format!("{id}/get1/rank"), || make().get(1).get_rank());
    number(values, &format!("{id}/get9/rank"), || make().get(9).get_rank());
}
fn school(id: u64, loaded: bool) -> School {
    let mut fields = BTreeMap::from([("id".into(), Value::U64(id)), ("version".into(), Value::I64(1))]);
    if loaded { fields.insert("rank".into(), Value::I64(id as i64)); }
    School::from_compact_row(CompactRow::from_map(fields)).unwrap()
}
fn main() {
    std::panic::set_hook(Box::new(|_| {}));
    let mut values = Vec::new();
    let root: Arc<String> = Arc::new("Private entity id=9001 must never enter the current diagnostic".into());
    number(&mut values, "scalar/value", || ValueExpression::new(EvalResult::Value(7), root.clone()));
    number(&mut values, "scalar/null", || ValueExpression::new(EvalResult::Null, root.clone()));
    number(&mut values, "scalar/missing", || ValueExpression::new(EvalResult::NotLoaded {
        failed_node: "scalar_field".into(), attempted_path: "a deliberately lossy path".into() }, root.clone()));
    let loaded = school(7, true);
    let missing = school(8, false);
    number(&mut values, "root/loaded/rank", || E::school(&loaded).get_rank());
    number(&mut values, "root/missing/rank", || E::school(&missing).get_rank());
    entity(&mut values, "entity/value", || SchoolExpression::new(EvalResult::Value(&loaded), root.clone()));
    entity(&mut values, "entity/null", || SchoolExpression::new(EvalResult::Null, root.clone()));
    entity(&mut values, "entity/missing", || SchoolExpression::new(EvalResult::NotLoaded {
        failed_node: "school".into(), attempted_path: "discarded".into() }, root.clone()));
    let data = SmartList::new(vec![school(7, true), school(11, true)]);
    let empty = SmartList::<School>::new(Vec::new());
    list(&mut values, "list/value", || SchoolListExpression::new(EvalResult::Value(&data), root.clone()));
    list(&mut values, "list/empty", || SchoolListExpression::new(EvalResult::Value(&empty), root.clone()));
    list(&mut values, "list/null", || SchoolListExpression::new(EvalResult::Null, root.clone()));
    list(&mut values, "list/missing", || SchoolListExpression::new(EvalResult::NotLoaded {
        failed_node: "school_list".into(), attempted_path: "discarded".into() }, root.clone()));
    println!("{}", Json::Array(values));
}
