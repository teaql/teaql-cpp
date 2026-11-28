//! Public immutable Checker catalogs, passive models and resolved presentations.
extern crate teaql_runtime;
use serde_json::{json, Value as Json};
use std::{collections::BTreeMap, sync::Arc};
use teaql_runtime::{Language, ObjectLocation};
use teaql_runtime::checker_messages::{CheckerMessageCatalog, CheckerPresentation,
    CheckerPresentationModel, MessageShape, ordinal};

fn location(value: &Json) -> ObjectLocation {
    let mut out = ObjectLocation::root();
    for segment in value.as_array().unwrap() {
        out = if let Some(name) = segment.as_str() { out.member(name) }
            else { out.element(usize::try_from(segment.as_u64().unwrap()).unwrap()) };
    }
    out
}
fn shape(value: &str) -> MessageShape {
    match value {
        "one" => MessageShape::One, "two" => MessageShape::Two, "deep" => MessageShape::Deep,
        _ => panic!("Unknown fixture shape"),
    }
}
fn parse_catalog(case: &Json) -> Json {
    match CheckerMessageCatalog::from_json(case["payload"].as_str().unwrap()) {
        Ok(_) => json!({"ok": true, "error": Json::Null}),
        Err(error) => json!({"ok": false, "error": error.to_string()}),
    }
}
fn parse_model(case: &Json) -> Json {
    let model = match CheckerPresentationModel::from_json(case["payload"].as_str().unwrap()) {
        Ok(value) => value,
        Err(error) => return json!({"ok": false, "phase": "parse", "revision": Json::Null,
            "error": error.to_string()}),
    };
    if let Some(source) = case["merge"].as_str() {
        let other = CheckerPresentationModel::from_json(source).unwrap();
        return match model.merge(&other) {
            Ok(value) => json!({"ok": true, "phase": "merge", "revision": value.revision(), "error": Json::Null}),
            Err(error) => json!({"ok": false, "phase": "merge", "revision": Json::Null, "error": error.to_string()}),
        };
    }
    json!({"ok": true, "phase": "parse", "revision": model.revision(), "error": Json::Null})
}
fn render(corpus: &Json, case: &Json) -> Json {
    let model = match case["model"].as_str() {
        None => CheckerPresentationModel::empty().clone(),
        Some(key) => Arc::new(CheckerPresentationModel::from_json(corpus["models"][key].as_str().unwrap()).unwrap()),
    };
    let catalog = match case["catalog"].as_str() {
        None => CheckerMessageCatalog::builtin().clone(),
        Some(key) => Arc::new(CheckerMessageCatalog::from_json(corpus["catalogs"][key].as_str().unwrap()).unwrap()),
    };
    let path = location(&case["path"]);
    let mut presentation = CheckerPresentation::capture(model, case["root"].as_str(), &path);
    if case["relocate"].is_array() { presentation = presentation.relocate(&location(&case["relocate"])); }
    let language = Language::from_code(case["language"].as_str().unwrap()).unwrap();
    let rule = case["rule"].as_str().unwrap();
    let selected = catalog.select(language, rule, presentation.shape());
    let arguments: BTreeMap<String, String> = corpus["arguments"].as_object().unwrap().iter()
        .map(|(key,value)| (key.to_owned(), value.as_str().unwrap().to_owned())).collect();
    let output = presentation.render(&catalog, &selected, &arguments);
    json!({"shape": format!("{:?}", presentation.shape()), "revision": presentation.model_revision(),
        "language": selected.language.code(), "exactLookup": catalog.lookup(language,rule,presentation.shape()).is_some(),
        "message": output.message, "warnings": output.warnings.into_iter().map(|value|value.code()).collect::<Vec<_>>()})
}
fn selection(corpus: &Json, case: &Json) -> Json {
    let catalog = match case["catalog"].as_str() {
        None => CheckerMessageCatalog::builtin().clone(),
        Some(key) => Arc::new(CheckerMessageCatalog::from_json(corpus["catalogs"][key].as_str().unwrap()).unwrap()),
    };
    let language = Language::from_code(case["language"].as_str().unwrap()).unwrap();
    let shape = shape(case["shape"].as_str().unwrap());
    let rule = case["rule"].as_str().unwrap();
    let selected = catalog.select(language,rule,shape);
    let arguments: BTreeMap<String, String> = corpus["arguments"].as_object().unwrap().iter()
        .map(|(key,value)| (key.to_owned(), value.as_str().unwrap().to_owned())).collect();
    json!({"language": selected.language.code(), "exactLookup": catalog.lookup(language,rule,shape).is_some(),
        "message": selected.render(&arguments)})
}
fn main() {
    let input = include_str!(env!("TEAQL_CHECKER_MESSAGE_CASES"));
    let corpus: Json = serde_json::from_str(input).unwrap();
    let cases: Vec<_> = corpus["cases"].as_array().unwrap().iter().map(|case| {
        let result = match case["operation"].as_str().unwrap() {
            "catalog" => parse_catalog(case), "model" => parse_model(case),
            "render" => render(&corpus, case), "selection" => selection(&corpus,case),
            "ordinal" => json!({"text": ordinal(case["position"].as_str().unwrap().parse::<u128>().unwrap())}),
            _ => panic!("Unknown public Checker fixture operation"),
        };
        json!({"id": case["id"], "result": result})
    }).collect();
    println!("{}", json!({"input": input, "cases": cases}));
}
