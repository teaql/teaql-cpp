use std::collections::BTreeMap;
use std::io::{self, BufRead};
use serde_json::{Value as J, json};
use teaql_core::{CompactRow, DataType, Entity, TeaqlEntity, Value};

#[derive(Clone, Debug, teaql_macros::TeaqlEntity)]
#[teaql(entity = "School",
    subtype(name = "Academy", table = "Legacy Academy", id_column = "Legacy ID"),
    subtype(name = "College", table = "college_data", id_column = "id"))]
struct PlainView {
    #[teaql(id)] id: u64,
    #[teaql(version)] version: i64,
    name: String,
    root: String,
    #[teaql(dynamic)] dynamic: BTreeMap<String, Value>,
    #[teaql(skip)] __load_state: teaql_core::eval::LoadState,
}

#[teaql_macros::teaql_entity]
#[derive(Clone, Debug, teaql_macros::TeaqlEntity)]
#[teaql(entity = "School",
    subtype(name = "Academy", table = "Legacy Academy", id_column = "Legacy ID"),
    subtype(name = "College", table = "college_data", id_column = "id"))]
struct RuntimeView {
    #[teaql(id)] id: u64,
    #[teaql(version)] version: i64,
    name: String,
    root: String,
    #[teaql(dynamic)] dynamic: BTreeMap<String, Value>,
    #[teaql(skip)] __load_state: teaql_core::eval::LoadState,
}

fn row(kind: &str) -> CompactRow {
    let mut fields = BTreeMap::from([
        ("id".into(), Value::U64(1)), ("version".into(), Value::I64(1)),
        ("name".into(), Value::from("Parent view")),
        ("root".into(), Value::from("A normal modeled field, not runtime state")),
    ]);
    if kind != "missing" {
        let value = match kind {
            "null" => Value::Null,
            "integer" => Value::I64(9),
            "unsigned" => Value::U64(9),
            "boolean" => Value::Bool(true),
            "typed_null" => Value::TypedNull(DataType::Text),
            "json" => Value::Json(json!("Academy")),
            name => Value::from(name),
        };
        fields.insert("_type_".into(), value);
    }
    CompactRow::from_map(fields)
}

fn result<T: Entity + Clone>(entity: T, root: &str, changes: J, other_view: J) -> J {
    let presentation = entity.clone().into_json();
    json!({"ok": true, "static_type": T::ENTITY_NAME,
        "runtime_type": entity.runtime_type(), "root": root,
        "json_type": presentation.get("_type_").cloned().unwrap_or(J::Null),
        "mutation_has_type": entity.clone().into_values().get("_type_").is_some(),
        "changes": changes, "other_view": other_view})
}

fn observe(input: &J) -> J {
    let kind = input["hint"].as_str().unwrap();
    let action = input["action"].as_str().unwrap();
    if input["carrier"] == "core" {
        match PlainView::from_compact_row(row(kind)) {
            Ok(mut entity) => {
                if action == "clone" { entity = entity.clone(); }
                result(entity.clone(), &entity.root, J::Null, J::Null)
            },
            Err(error) => json!({"ok": false, "entity": error.entity, "message": error.message}),
        }
    } else {
        match RuntimeView::from_compact_row(row(kind)) {
            Ok(mut entity) => {
                let other = RuntimeView::from_compact_row(row("College")).unwrap();
                match action {
                    "clone" => entity = entity.clone(),
                    "shared" => entity.on_loaded(other.__teaql_runtime_state()),
                    "loaded" => entity.__teaql_runtime_state = entity.__teaql_runtime_state().clone()
                        .with_loaded_view_from(other.__teaql_runtime_state()),
                    "fresh" => entity.__teaql_runtime_state = teaql_runtime::EntityRuntimeState::fresh_with_shared_graph(entity.__teaql_runtime_state()),
                    _ => (),
                }
                result(entity.clone(), &entity.root,
                    json!(entity.__teaql_runtime_state().current_change_set().changes().len()),
                    json!(entity.__teaql_runtime_state().loaded_runtime_type("Other").is_some()))
            },
            Err(error) => json!({"ok": false, "entity": error.entity, "message": error.message}),
        }
    }
}

fn main() {
    for line in io::stdin().lock().lines() {
        let input: J = serde_json::from_str(&line.unwrap()).unwrap();
        println!("{}", observe(&input));
    }
}
