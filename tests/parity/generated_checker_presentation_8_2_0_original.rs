//! Actual generated module assembly and complete configured Checker findings.
extern crate teaql_runtime;
use serde_json::{json, Value as Json};
use teaql_core::Value;
use teaql_runtime::{CheckResult, CheckRule, JsonFieldNamingProfile, ObjectLocation,
    RuntimeModule, UserContext};

fn module(name: &str) -> RuntimeModule {
    match name {
        "module" => domain::module(),
        "with_checkers" => domain::module_with_checkers(),
        "with_behaviors" => domain::module_with_behaviors(),
        "with_behaviors_and_checkers" => domain::module_with_behaviors_and_checkers(),
        _ => panic!("Unknown generated module factory"),
    }
}

fn findings(context: &UserContext, corpus: &Json) -> Json {
    Json::Array(corpus["findings"].as_array().unwrap().iter().map(|input| {
        let mut location = ObjectLocation::root();
        for segment in input["path"].as_array().unwrap() {
            location = if let Some(name) = segment.as_str() { location.member(name) }
                else { location.element(usize::try_from(segment.as_u64().unwrap()).unwrap()) };
        }
        let rule = match input["rule"].as_str().unwrap() {
            "required" => CheckRule::Required,
            "min_string_length" => CheckRule::MinStringLength,
            _ => panic!("Unknown generated finding rule"),
        };
        let mut result = CheckResult::new(rule, location);
        if let Some(value) = input["input"].as_str() {
            result.input_value = Some(Value::Text(value.to_owned()));
        }
        if let Some(value) = input["system"].as_u64() {
            result.system_value = Some(Value::U64(value));
        }
        let mut results = vec![result];
        context.translate_check_results_from(input["origin"].as_str().unwrap(), &mut results);
        let result = &results[0];
        json!({"id":input["id"], "human":result.to_string(), "debug":format!("{result:?}"),
            "wire":[result.to_wire(JsonFieldNamingProfile::CamelCase),
                    result.to_wire(JsonFieldNamingProfile::SnakeCase),
                    result.to_wire(JsonFieldNamingProfile::PascalCase)]})
    }).collect())
}

fn main() {
    let input = include_str!(env!("TEAQL_GENERATED_CHECKER_PRESENTATION_CASES"));
    let corpus: Json = serde_json::from_str(input).unwrap();
    let mut cases = Vec::new();
    for scene in corpus["cases"].as_array().unwrap() {
        let generated = module(scene["factory"].as_str().unwrap());
        let mut context = match scene["assembly"].as_str().unwrap() {
            "apply" => {
                let mut context = UserContext::new();
                generated.clone().apply_to(&mut context);
                context
            },
            "into_context" => generated.clone().into_context(),
            _ => panic!("Unknown assembly operation"),
        };
        context.set_language_code(scene["language"].as_str().unwrap()).unwrap();
        let before = findings(&context, &corpus);
        drop(generated);
        cases.push(json!({"id":scene["id"], "before":before, "afterDrop":findings(&context,&corpus)}));
    }
    let mut context = domain::module().into_context();
    let mut retained = Vec::new();
    for language in ["en", "fr", "zh-CN", "ja"] {
        context.set_language_code(language).unwrap();
        retained.push(json!({"language":language,"findings":findings(&context,&corpus)}));
    }
    println!("{}", json!({"input":input,"cases":cases,"retained":retained}));
}
