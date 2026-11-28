//! Public generated model batch decoding and exact per-entity serialization.
use domain::{Academy, Platform, ResearchAcademy, School, SchoolProfile};
use serde_json::{json, Value as Json};
use teaql_core::Entity;
use teaql_core::object_location::JsonFieldNamingProfile;
use domain::ServiceRuntime as UserContext;

fn observed<T: Entity>(user_context: &UserContext, payload: &str, profile: JsonFieldNamingProfile) -> Json {
    let entities = match domain::generated_entity_json_model().deserialize_many::<T>(user_context, payload, profile) {
        Ok(entities) => entities,
        Err(error) => return json!({"ok": false, "phase": "decode", "values": Json::Null,
            "texts": Json::Null, "wire": error.to_wire(), "human": error.to_string()}),
    };
    let mut values = Vec::new();
    let mut texts = Vec::new();
    for entity in &entities {
        let text = match user_context.encode_entity_json(entity, profile) {
            Ok(text) => text,
            Err(error) => return json!({"ok": false, "phase": "encode", "values": Json::Null,
                "texts": Json::Null, "wire": error.to_wire(), "human": error.to_string()}),
        };
        values.push(serde_json::from_str::<Json>(&text).unwrap());
        texts.push(text);
    }
    json!({"ok": true, "phase": "roundtrip", "values": values, "texts": texts,
        "wire": Json::Null, "human": Json::Null})
}

fn main() {
    let input = include_str!(env!("TEAQL_GENERATED_JSON_BATCH_CASES"));
    let corpus: Json = serde_json::from_str(input).unwrap();
    let mut cases = Vec::new();
    for case in corpus["cases"].as_array().unwrap() {
        let profile = match case["profile"].as_str().unwrap() {
            "camel" => JsonFieldNamingProfile::CamelCase,
            "snake" => JsonFieldNamingProfile::SnakeCase,
            "pascal" => JsonFieldNamingProfile::PascalCase,
            _ => panic!("Unknown fixture profile"),
        };
        let user_context = match case["module"].as_str().unwrap() {
            "plain" => domain::module().into_context(),
            "checkers" => domain::module_with_checkers().into_context(),
            "behaviors" => domain::module_with_behaviors().into_context(),
            "both" => domain::module_with_behaviors_and_checkers().into_context(),
            "missing" => UserContext::new(),
            _ => panic!("Unknown fixture module"),
        };
        let payload = case["payload"].as_str().unwrap();
        let result = match case["entity"].as_str().unwrap() {
            "School" => observed::<School>(&user_context, payload, profile),
            "Academy" => observed::<Academy>(&user_context, payload, profile),
            "ResearchAcademy" => observed::<ResearchAcademy>(&user_context, payload, profile),
            "Platform" => observed::<Platform>(&user_context, payload, profile),
            "SchoolProfile" => observed::<SchoolProfile>(&user_context, payload, profile),
            _ => panic!("Unknown fixture entity"),
        };
        cases.push(json!({"id": case["id"], "result": result}));
    }
    println!("{}", json!({"input": input, "defaultProfile": format!("{:?}", domain::generated_json_field_naming_profile()),
        "mappings": domain::generated_wire_field_mappings(), "aliases": domain::generated_wire_field_aliases(),
        "cases": cases}));
}
