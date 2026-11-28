//! Public generated readonly subtype admission, identity and carrier boundaries.
use domain::{Academy, Platform, ResearchAcademy, School};
use serde_json::{json, Value as Json};
use std::collections::BTreeMap;
use teaql_core::{CompactRow, DataType, Entity, Value};

const HINTS: [&str; 16] = ["missing", "null", "School", "Academy", "ResearchAcademy",
    "Platform", "Unknown", "school", "", "integer", "unsigned", "boolean",
    "typed_null", "json_string", "json_null", "invalid_hint_bad_scalar"];

fn row(hint: &str) -> CompactRow {
    let mut fields = BTreeMap::from([
        ("id".into(), Value::U64(7)),
        ("version".into(), Value::I64(1)),
        ("name".into(), Value::from("Readonly view")),
        ("rank".into(), Value::I64(3)),
    ]);
    if hint != "missing" {
        let value = match hint {
            "null" => Value::Null,
            "integer" => Value::I64(9),
            "unsigned" => Value::U64(9),
            "boolean" => Value::Bool(false),
            "typed_null" => Value::TypedNull(DataType::Text),
            "json_string" => Value::Json(json!("Academy")),
            "json_null" => Value::Json(Json::Null),
            "invalid_hint_bad_scalar" => Value::from("Unknown"),
            value => Value::from(value),
        };
        fields.insert("_type_".into(), value);
    }
    if hint == "invalid_hint_bad_scalar" {
        fields.insert("rank".into(), Value::from("Invalid modeled Integer"));
    }
    CompactRow::from_map(fields)
}

fn observe<T: Entity + Clone>(values: &mut Vec<Json>, prefix: &str) {
    for hint in HINTS {
        let id = format!("{prefix}/{hint}");
        match T::from_compact_row(row(hint)) {
            Err(error) => values.push(json!({"id": id, "ok": false,
                "entity": error.entity, "message": error.message})),
            Ok(mut entity) => {
                let runtime_type = entity.runtime_type().to_owned();
                let clone_runtime_type = entity.clone().runtime_type().to_owned();
                let type_property = entity.dynamic_property("_type_").is_some();
                let type_present = entity.has_dynamic_property("_type_");
                let values_have_type = entity.clone().into_values().get("_type_").is_some();
                let presentation = entity.clone().into_json();
                let other = School::from_compact_row(row("Academy")).unwrap();
                entity.on_loaded(other.__teaql_runtime_state_any().expect("generated runtime state"));
                values.push(json!({"id": id, "ok": true, "static_type": T::ENTITY_NAME,
                    "runtime_type": runtime_type, "clone_runtime_type": clone_runtime_type,
                    "shared_graph_runtime_type": entity.runtime_type(),
                    "type_property": type_property, "type_present": type_present,
                    "mutation_has_type": values_have_type,
                    "json_type": presentation.get("_type_").cloned().unwrap_or(Json::Null)}));
            },
        }
    }
}

fn main() {
    let mut values = Vec::new();
    observe::<School>(&mut values, "school");
    observe::<Academy>(&mut values, "academy");
    observe::<ResearchAcademy>(&mut values, "research_academy");
    observe::<Platform>(&mut values, "platform");
    println!("{}", Json::Array(values));
}
