//! Complete typed builtin JSON and public projection-helper observations.
use domain::{ScalarProbe, Q};
use serde_json::{json, Value as Json};
use teaql_core::{Entity, object_location::JsonFieldNamingProfile, request::QuerySelection};

fn observed(payload: &str, profile: JsonFieldNamingProfile) -> Json {
    let user_context = domain::module_with_checkers().into_context();
    match user_context.decode_entity_json::<ScalarProbe>(payload, profile) {
        Err(error) => json!({"ok": false, "phase": "decode", "value": Json::Null,
            "text": Json::Null, "wire": error.to_wire(), "human": error.to_string()}),
        Ok(entity) => match user_context.encode_entity_json(&entity, profile) {
            Ok(text) => json!({"ok": true, "phase": "roundtrip",
                "value": serde_json::from_str::<Json>(&text).unwrap(), "text": text,
                "wire": Json::Null, "human": Json::Null}),
            Err(error) => json!({"ok": false, "phase": "encode", "value": Json::Null,
                "text": Json::Null, "wire": error.to_wire(), "human": error.to_string()}),
        },
    }
}

fn main() {
    let input = include_str!(env!("TEAQL_GENERATED_JSON_CASES"));
    let corpus: Json = serde_json::from_str(input).unwrap();
    let cases: Vec<Json> = corpus["cases"].as_array().unwrap().iter().map(|case| {
        let profile = match case["profile"].as_str().unwrap() {
            "camel" => JsonFieldNamingProfile::CamelCase,
            "snake" => JsonFieldNamingProfile::SnakeCase,
            "pascal" => JsonFieldNamingProfile::PascalCase,
            _ => panic!("Unknown scalar profile"),
        };
        json!({"id": case["id"], "result": observed(case["payload"].as_str().unwrap(), profile)})
    }).collect();
    let mut queries = Vec::new();
    macro_rules! record {
        ($id:expr, $request:expr) => {{
            let request = $request;
            queries.push(json!({"id": $id, "selection": format!("{:?}", QuerySelection::from(request))}));
        }};
    }
    record!("scalar/default", Q::scalar_probes());
    record!("scalar/self", Q::scalar_probes().select_self());
    record!("scalar/all", Q::scalar_probes().select_all());
    record!("scalar/children", Q::scalar_probes().select_children());
    record!("scalar/any", Q::scalar_probes().select_any());
    record!("tenant/default", Q::tenants());
    record!("tenant/self", Q::tenants().select_self());
    record!("tenant/all", Q::tenants().select_all());
    record!("tenant/children", Q::tenants().select_children());
    record!("tenant/any", Q::tenants().select_any());
    println!("{}", json!({"input": input, "cases": cases, "queries": queries}));
}
