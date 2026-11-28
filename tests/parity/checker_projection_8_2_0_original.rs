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

struct Renderer { mode: String, calls: Arc<Mutex<Vec<Json>>> }
impl CheckerMessageRenderer for Renderer {
    fn render(&self, request: &CheckerMessageRequest) -> Result<CheckerMessageOutput, CheckerMessageRenderError> {
        self.calls.lock().unwrap().push(json!({"mode":self.mode,"revision":request.presentation.model_revision(),
            "shape":format!("{:?}",request.presentation.shape()),"language":request.selection.language.code(),
            "arguments":request.safe_arguments,"selected":request.selection.render(&request.safe_arguments),
            "hiddenRuleVisible":request.catalog.lookup(teaql_runtime::Language::English,"checker.hidden",request.presentation.shape()).is_some()}));
        match self.mode.as_str() {
            "error" => Err(CheckerMessageRenderError),
            "empty" => Ok(CheckerMessageOutput { message:"  ".into(),warnings:Default::default() }),
            "panic" => panic!("renderer panic"),
            "literal" | "secret" => Ok(CheckerMessageOutput { message: if self.mode=="secret" {
                "Renderer private-contact-314159 rejected".into() } else { "Renderer literal".into() }, warnings:Default::default() }),
            "echo" => StandardCheckerMessageRenderer.render(request),
            _ => panic!("Unknown custom renderer"),
        }
    }
}
struct Rules(CheckResults);
impl Checker for Rules {
    fn entity(&self) -> &str { "Entry" }
    fn check_and_fix(&self, _: &UserContext, _: &mut EntityValues, _: &ObjectLocation, out: &mut CheckResults) {
        out.extend(self.0.clone());
    }
}
fn set_renderer(context: &mut UserContext, mode: &str, calls: &Arc<Mutex<Vec<Json>>>) {
    if mode=="standard" { context.set_checker_message_renderer(Arc::new(StandardCheckerMessageRenderer)); }
    else { context.set_checker_message_renderer(Arc::new(Renderer { mode:mode.into(),calls:calls.clone() })); }
}
fn set_model(context: &mut UserContext, corpus: &Json, key: &str) {
    context.set_checker_presentation_model(Arc::new(CheckerPresentationModel::from_json(corpus["models"][key].as_str().unwrap()).unwrap()));
}
fn set_catalog(context: &mut UserContext, corpus: &Json, key: &str) {
    context.set_checker_message_catalog(Arc::new(CheckerMessageCatalog::from_json(corpus["catalogs"][key].as_str().unwrap()).unwrap()));
}
fn set_legacy(context: &mut UserContext, corpus: &Json, key: &str) {
    context.set_i18n_catalog(Arc::new(I18nCatalog::from_json(corpus["legacy"][key].as_str().unwrap()).unwrap()));
}
fn observe(corpus: &Json, scene: &Json) -> Json {
    let original: CheckResults=scene["findings"].as_array().unwrap().iter().map(finding).collect();
    let masking=scene["init"]["masking"].as_str().unwrap();
    let mut entry=EntityDescriptor::new("Entry")
        .property(PropertyDescriptor::new("contact_phone",DataType::Text).column_name("phone_storage"));
    if masking=="property" || masking=="relation" { entry=entry.audit_mask_fields(vec!["contact_phone".into()]); }
    if masking=="relation" { entry=entry.relation(teaql_core::RelationDescriptor::new("contact","Catalog").local_key("contact_phone")); }
    let mut context=UserContext::new().with_metadata(InMemoryMetadataStore::new()
        .with_entity(EntityDescriptor::new("Catalog")).with_entity(entry))
        .with_checker_registry(InMemoryCheckerRegistry::new().with_checker(Rules(original.clone())));
    let calls=Arc::new(Mutex::new(Vec::new()));
    let init=&scene["init"];
    if let Some(key)=init["model"].as_str() { set_model(&mut context,corpus,key); }
    if let Some(key)=init["catalog"].as_str() { set_catalog(&mut context,corpus,key); }
    if let Some(key)=init["legacy"].as_str() { set_legacy(&mut context,corpus,key); }
    set_renderer(&mut context,init["renderer"].as_str().unwrap(),&calls);
    let mut results=original.clone(); let mut snapshots=Vec::new();
    for step in scene["steps"].as_array().unwrap() {
        let index=step["index"].as_u64().unwrap_or(0) as usize;
        let mut error=Json::Null; let mut equal=Json::Null; let mut checked_values=Json::Null;
        match step["action"].as_str().unwrap() {
            "render" => {
                context.set_language_code(step["language"].as_str().unwrap()).unwrap();
                if std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
                    if let Some(origin)=step["origin"].as_str() { context.translate_check_results_from(origin,&mut results); }
                    else { context.translate_check_results(&mut results); }
                })).is_err() { error=json!("renderer panic"); }
            },
            "relocate" => results[index].location=location(&step["path"]),
            "rule" => results[index].rule=rule(step["rule"].as_str().unwrap()),
            "input" => results[index].input_value=value(&step["value"]),
            "message" => results[index].message=Some(step["message"].as_str().unwrap().into()),
            "clear_message" => results[index].message=None,
            "catalog" => set_catalog(&mut context,corpus,step["key"].as_str().unwrap()),
            "legacy" => set_legacy(&mut context,corpus,step["key"].as_str().unwrap()),
            "model" => set_model(&mut context,corpus,step["key"].as_str().unwrap()),
            "renderer" => set_renderer(&mut context,step["mode"].as_str().unwrap(),&calls),
            "invalid_catalog" => if let Err(value)=context.install_checker_message_catalog(step["source"].as_str().unwrap()) { error=json!(value.to_string()); },
            "clone" => { let copy=results.clone();equal=json!(copy==results);results=copy; },
            "checker" => {
                let input:BTreeMap<String,Value>=step["values"].as_object().unwrap().iter().map(|(key,v)|(key.clone(),value(v).unwrap())).collect();
                let mut values=EntityValues::from(input);
                match context.check_and_fix_values("Entry",&mut values) {
                    Err(RuntimeError::Check(value)) => results=value,
                    other => panic!("Expected original Checker findings, got {other:?}"),
                }
                let values:BTreeMap<String,Json>=values.iter().map(|(key,v)|(key.clone(),v.to_json_value())).collect();
                checked_values=json!(values);
            },
            _ => panic!("Unknown rendering action"),
        }
        snapshots.push(json!({"action":step["action"],"findings":wire(&results),"calls":calls.lock().unwrap().clone(),
            "error":error,"equal":equal,"values":checked_values}));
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
