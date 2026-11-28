//! Actual generated E reads and finalized field bounds for the builtin fixture.
extern crate teaql_runtime;
use domain::{E, ScalarProbe, ScalarProbeChecker};
use serde_json::{json, Value as Json};
use std::collections::BTreeMap;
use teaql_core::{Entity, object_location::JsonFieldNamingProfile};
use teaql_runtime::{CheckResults, EntityValues, ObjectLocation, TypedChecker};

fn read(entity: &ScalarProbe, field: &str) -> Json {
    macro_rules! evaluate {
        ($getter:ident) => {
            match E::scalar_probe(entity).$getter().try_eval() {
                Ok(value) => json!({"ok": true, "value": value, "wire": Json::Null, "human": Json::Null}),
                Err(error) => json!({"ok": false, "value": Json::Null,
                    "wire": error.to_wire(), "human": error.to_string()}),
            }
        };
    }
    match field {
        "plain_text" => evaluate!(get_plain_text),
        "optional_plain_text" => evaluate!(get_optional_plain_text),
        "large_text" => evaluate!(get_large_text),
        "optional_large_text" => evaluate!(get_optional_large_text),
        "secret_text" => evaluate!(get_secret_text),
        "optional_secret_text" => evaluate!(get_optional_secret_text),
        "unique_text" => evaluate!(get_unique_text),
        "optional_unique_text" => evaluate!(get_optional_unique_text),
        "integer_value" => evaluate!(get_integer_value),
        "optional_integer_value" => evaluate!(get_optional_integer_value),
        "long_value" => evaluate!(get_long_value),
        "optional_long_value" => evaluate!(get_optional_long_value),
        "float_value" => evaluate!(get_float_value),
        "optional_float_value" => evaluate!(get_optional_float_value),
        "double_value" => evaluate!(get_double_value),
        "optional_double_value" => evaluate!(get_optional_double_value),
        "decimal_value" => evaluate!(get_decimal_value),
        "optional_decimal_value" => evaluate!(get_optional_decimal_value),
        "bool_value" => evaluate!(get_bool_value),
        "optional_bool_value" => evaluate!(get_optional_bool_value),
        "json_value" => evaluate!(get_json_value),
        "optional_json_value" => evaluate!(get_optional_json_value),
        "date_value" => evaluate!(get_date_value),
        "optional_date_value" => evaluate!(get_optional_date_value),
        "time_value" => evaluate!(get_time_value),
        "optional_time_value" => evaluate!(get_optional_time_value),
        "timestamp_value" => evaluate!(get_timestamp_value),
        "optional_timestamp_value" => evaluate!(get_optional_timestamp_value),
        "created_at" => evaluate!(get_created_at),
        "updated_at" => evaluate!(get_updated_at),
        _ => panic!("Unknown declared scalar field"),
    }
}

fn observe(case: &Json) -> Json {
    let user_context = domain::module_with_checkers().into_context();
    let profile = match case["profile"].as_str().unwrap() {
        "camel" => JsonFieldNamingProfile::CamelCase,
        "snake" => JsonFieldNamingProfile::SnakeCase,
        "pascal" => JsonFieldNamingProfile::PascalCase,
        _ => panic!("Unknown scalar naming profile"),
    };
    match user_context.decode_entity_json::<ScalarProbe>(case["payload"].as_str().unwrap(), profile) {
        Err(error) => json!({"id": case["id"], "ok": false, "loaded": Json::Null,
            "error": {"wire": error.to_wire(), "human": error.to_string()},
            "read": Json::Null, "values": Json::Null, "findings": []}),
        Ok(entity) => {
            let field = case["field"].as_str().unwrap();
            let loaded = entity.is_loaded(field);
            let evaluated = read(&entity, field);
            let values = EntityValues::from(entity.into_values());
            let mut findings = CheckResults::new();
            let location = ObjectLocation::root().member("scalar_probe_list").element(2);
            ScalarProbeChecker::default().check_fixed_values(&user_context, &values, &location, &mut findings);
            let named: BTreeMap<String, Json> = values.iter()
                .map(|(name, value)| (name.clone(), value.to_json_value())).collect();
            json!({"id": case["id"], "ok": true, "error": Json::Null, "loaded": loaded,
                "read": evaluated, "values": named, "findings": findings.iter()
                    .map(|finding| finding.to_wire(JsonFieldNamingProfile::CamelCase)).collect::<Vec<_>>()})
        }
    }
}

fn main() {
    let input = include_str!(env!("TEAQL_GENERATED_JSON_CASES"));
    let corpus: Json = serde_json::from_str(input).unwrap();
    println!("{}", json!({"input": input,
        "managed": ScalarProbeChecker::default().managed_context_fields(),
        "cases": corpus["cases"].as_array().unwrap().iter().map(observe).collect::<Vec<_>>()}));
}
