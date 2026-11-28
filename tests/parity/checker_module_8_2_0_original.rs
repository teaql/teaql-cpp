//! Public Context rendering, repeated projection, resource replacement and callbacks.
extern crate teaql_runtime;
use serde_json::{json, Value as Json};
use std::{collections::BTreeMap, process::Command, sync::{Arc, Mutex}};
use teaql_core::{DataType, EntityDescriptor, PropertyDescriptor, Value};
use teaql_runtime::{CheckResult, CheckResults, CheckRule, Checker, EntityValues,
    I18nCatalog, InMemoryCheckerRegistry, InMemoryMetadataStore, JsonFieldNamingProfile,
    ObjectLocation, RuntimeError, UserContext};
use teaql_runtime::checker_messages::{CheckerMessageCatalog, CheckerMessageOutput,
    CheckerMessageRenderer, CheckerMessageRenderError, CheckerMessageRequest,
    CheckerPresentationModel, StandardCheckerMessageRenderer};

fn value(input: &Json) -> Option<Value> {
    let raw = &input["value"];
    Some(match input["kind"].as_str().unwrap() {
        "absent" => return None, "null" => Value::Null, "typed_null" => Value::TypedNull(DataType::Text),
        "text" => Value::Text(raw.as_str().unwrap().into()), "i64" => Value::I64(raw.as_i64().unwrap()),
        "u64" => Value::U64(raw.as_u64().unwrap()), "bool" => Value::Bool(raw.as_bool().unwrap()),
        "f64" => Value::F64(if let Some(text) = raw.as_str() { text.parse().unwrap() } else { raw.as_f64().unwrap() }),
        "decimal" => Value::Decimal(raw.as_str().unwrap().parse().unwrap()),
        "date" => Value::Date(raw.as_str().unwrap().parse().unwrap()),
        "timestamp" => Value::Timestamp(teaql_core::time::Timestamp(raw.as_i64().unwrap())),
        "json" => Value::Json(raw.clone()),
        "binary" => Value::Binary(raw.as_array().unwrap().iter().map(|n| u8::try_from(n.as_u64().unwrap()).unwrap()).collect()),
        "list" => Value::List(raw.as_array().unwrap().iter().map(|v| value(v).unwrap()).collect()),
        "object" => Value::Object(raw.as_object().unwrap().iter().map(|(k,v)| (k.clone(),value(v).unwrap())).collect()),
        _ => panic!("Unknown typed rendering value"),
    })
}
fn rule(input: &str) -> CheckRule {
    match input {
        "required" => CheckRule::Required, "invalid_type" => CheckRule::InvalidType,
        "min" => CheckRule::Min, "max" => CheckRule::Max,
        "min_string_length" => CheckRule::MinStringLength, "max_string_length" => CheckRule::MaxStringLength,
        "context_root_missing" => CheckRule::ContextRootMissing, "context_root_mismatch" => CheckRule::ContextRootMismatch,
        "invalid_deletion_state" => CheckRule::InvalidDeletionState,
        "invalid_version_state" => CheckRule::InvalidVersionState, "version_exhausted" => CheckRule::VersionExhausted,
        _ => panic!("Unknown rendering rule"),
    }
}
fn location(input: &Json) -> ObjectLocation {
    let mut out = ObjectLocation::root();
    for part in input.as_array().unwrap() {
        out = if let Some(name) = part.as_str() { out.member(name) }
            else { out.element(usize::try_from(part.as_u64().unwrap()).unwrap()) };
    }
    out
}
fn finding(input: &Json) -> CheckResult {
    let mut out = CheckResult::new(rule(input["rule"].as_str().unwrap()), location(&input["path"]));
    out.input_value = value(&input["input"]); out.system_value = value(&input["system"]);
    out.message = input["message"].as_str().map(str::to_owned);
    out.entity_type = input["entity"].as_str().map(str::to_owned);
    out.source_instance_path = input["sourcePath"].as_str().map(str::to_owned);
    out
}
fn wire(results: &CheckResults) -> Json {
    Json::Array(results.iter().map(|item| json!({"human":item.to_string(), "debug":format!("{item:?}"),
        "wire":[item.to_wire(JsonFieldNamingProfile::CamelCase),item.to_wire(JsonFieldNamingProfile::SnakeCase),
            item.to_wire(JsonFieldNamingProfile::PascalCase)]})).collect())
}


struct Recorder(Arc<Mutex<Vec<Json>>>);
impl CheckerMessageRenderer for Recorder {
    fn render(&self, request: &CheckerMessageRequest) -> Result<CheckerMessageOutput, CheckerMessageRenderError> {
        self.0.lock().unwrap().push(json!({
            "revision":request.presentation.model_revision(),
            "language":request.selection.language.code(),
            "shape":format!("{:?}",request.presentation.shape()),
            "arguments":request.safe_arguments,
            "selected":request.selection.render(&request.safe_arguments)
        }));
        StandardCheckerMessageRenderer.render(request)
    }
}
fn model(corpus: &Json, key: &str) -> CheckerPresentationModel {
    if key=="merged" { return model(corpus,"base").merge(&model(corpus,"extra")).unwrap(); }
    CheckerPresentationModel::from_json(corpus["models"][key].as_str().unwrap()).unwrap()
}
fn module(corpus: &Json, raw: &Json) -> teaql_runtime::RuntimeModule {
    let mut out=teaql_runtime::RuntimeModule::new();
    if let Some(name)=raw["marker"].as_str() { out=out.descriptor(EntityDescriptor::new(name)); }
    if let Some(key)=raw["model"].as_str() { out=out.checker_presentation_model(Arc::new(model(corpus,key))); }
    if let Some(code)=raw["language"].as_str() { out=out.language(teaql_runtime::Language::from_code(code).unwrap()); }
    out
}
fn observe(corpus: &Json, scene: &Json) -> Json {
    let mut modules:BTreeMap<String,teaql_runtime::RuntimeModule>=scene["modules"].as_array().unwrap().iter()
        .map(|raw|(raw["id"].as_str().unwrap().into(),module(corpus,raw))).collect();
    let into=scene["init"]["contextModule"].as_str();
    let mut context=if let Some(name)=into { modules[name].clone().into_context() } else { UserContext::new() };
    if into.is_none() { context.set_language_code(scene["init"]["language"].as_str().unwrap()).unwrap(); }
    let original:CheckResults=scene["findings"].as_array().unwrap().iter().map(finding).collect();
    let mut results=original.clone();
    let calls=Arc::new(Mutex::new(Vec::new()));
    let mut snapshots=Vec::new();
    for step in scene["steps"].as_array().unwrap() {
        match step["action"].as_str().unwrap() {
            "apply" => modules[step["module"].as_str().unwrap()].clone().apply_to(&mut context),
            "clone_module" => {
                let copy=modules[step["module"].as_str().unwrap()].clone();
                modules.insert(step["destination"].as_str().unwrap().into(),copy);
            },
            "configure_model" => {
                let key=step["module"].as_str().unwrap();
                let updated=modules[key].clone().checker_presentation_model(Arc::new(model(corpus,step["model"].as_str().unwrap())));
                modules.insert(key.into(),updated);
            },
            "observe" => {
                context.set_checker_message_renderer(Arc::new(Recorder(calls.clone())));
                let mut fresh=original.clone();
                context.translate_check_results_from("Catalog",&mut fresh);
                context.set_checker_message_renderer(Arc::new(StandardCheckerMessageRenderer));
                results=original.clone();
                context.translate_check_results_from("Catalog",&mut results);
            },
            "rerender" => context.translate_check_results_from("Catalog",&mut results),
            _ => panic!("Unknown module scene action"),
        }
        snapshots.push(json!({"action":step["action"],"findings":wire(&results),
            "calls":calls.lock().unwrap().clone(),"error":Json::Null,"equal":Json::Null,
            "values":{"language":context.language().code(),"hasOne":context.entity("One").is_some(),
                      "hasTwo":context.entity("Two").is_some()}}));
    }
    json!({"id":scene["id"],"snapshots":snapshots,"cachedSource":wire(&original)})
}
fn main() {
    let input=include_str!(env!("TEAQL_CHECKER_RENDERING_CASES"));
    let corpus:Json=serde_json::from_str(input).unwrap();
    if let Ok(index)=std::env::var("TEAQL_CHECKER_RENDERING_SCENE") {
        std::panic::set_hook(Box::new(|_|{}));
        println!("{}",observe(&corpus,&corpus["cases"][index.parse::<usize>().unwrap()]));
        return;
    }
    let mut profiles=Vec::new();
    for profile in corpus["profiles"].as_array().unwrap() {
        let name=profile["name"].as_str().unwrap();let mut cases=Vec::new();
        for (index,scene) in corpus["cases"].as_array().unwrap().iter().enumerate() {
            if !scene["profiles"].as_array().unwrap().iter().any(|v|v==name) { continue; }
            let mut command=Command::new(std::env::current_exe().unwrap());
            command.env("TEAQL_CHECKER_RENDERING_SCENE",index.to_string()).env("TEAQL_LOG_ENDPOINT","off")
                .env_remove("TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS");
            if let Some(ack)=profile["ack"].as_str() { command.env("TEAQL_ALLOW_SENSITIVE_PLAINTEXT_LOGS",ack); }
            let result=command.output().unwrap();
            if !result.status.success() { panic!("Original scene {} failed: {}",scene["id"],String::from_utf8_lossy(&result.stderr)); }
            let observation:Json=serde_json::from_slice(&result.stdout).unwrap();
            let warnings:Vec<_>=String::from_utf8(result.stderr).unwrap().lines()
                .filter(|line|line.starts_with("CHECKER_MESSAGE_")).map(str::to_owned).collect();
            cases.push(json!({"observation":observation,"warnings":warnings}));
        }
        profiles.push(json!({"id":name,"cases":cases}));
    }
    println!("{}",json!({"input":input,"profiles":profiles}));
}
