//! Actual locked generated Checker split dispatch, Context functions and bounds.
extern crate teaql_runtime;
use domain::{Probe, ProbeChecker, ProbeCheckerLogic};
use serde_json::{json, Value as Json};
use std::{collections::{BTreeMap, BTreeSet}, str::FromStr, sync::{Arc, Mutex}};
use teaql_core::{CompactRow, Decimal, Entity, TeaqlEntity, Value, time::Timestamp};
use teaql_runtime::{Checker, CheckObjectStatus, CheckResults, ContextFixError, ContextFixInput,
    ContextFixResolver, EntityValues, JsonFieldNamingProfile, ObjectLocation, TypedChecker,
    TypedEntityChecker, UserContext};

#[derive(Clone)]
struct Logic { trace: Arc<Mutex<Vec<String>>>, action: String, custom: bool }
impl ProbeCheckerLogic for Logic {
    fn custom_context_fields(&self) -> &'static [&'static str] {
        if self.custom { &["custom_note"] } else { &[] }
    }
    fn fix_probe(&self, _: &UserContext, entity: &mut Probe, _: CheckObjectStatus,
        _: &ObjectLocation, _: &mut CheckResults) {
        self.trace.lock().unwrap().push("fix".into());
        entity.update_name("good");
        entity.update_score(3);
    }
    fn check_and_fix_probe(&self, _: &UserContext, entity: &mut Probe, _: CheckObjectStatus,
        _: &ObjectLocation, _: &mut CheckResults) {
        self.trace.lock().unwrap().push("legacy_unused".into());
        if self.action == "repair" { entity.update_name("good"); entity.update_score(3); }
        if self.action == "invalidate" { entity.update_score(99); }
    }
    fn check_probe(&self, _: &UserContext, entity: &Probe, _: CheckObjectStatus,
        _: &ObjectLocation, _: &mut CheckResults) {
        self.trace.lock().unwrap().push(format!("check:{}:{}", entity.name(), entity.score()));
    }
}
#[derive(Clone)]
struct Resolver { trace: Arc<Mutex<Vec<String>>>, mode: String }
impl ContextFixResolver for Resolver {
    fn resolve(&self, _: &UserContext, input: &ContextFixInput<'_>) -> Result<Value, ContextFixError> {
        self.trace.lock().unwrap().push(format!("resolve:{}:{}:{}:{}:{}", input.entity,
            input.field, input.function, input.status.as_str(), input.arguments.join("|")));
        if self.mode == "fail" { return Err(ContextFixError); }
        if self.mode == "wrong" { return Ok(Value::Bool(true)); }
        match input.function {
            "actorName" => Ok(Value::Text(input.arguments.first().cloned().unwrap_or_default())),
            "now" => Ok(Value::I64(1234)), "tenantFromContext" => Ok(Value::U64(1)),
            _ => Err(ContextFixError),
        }
    }
}
fn base() -> BTreeMap<String, Value> {
    BTreeMap::from([
        ("id".into(), Value::U64(7)), ("version".into(), Value::I64(1)),
        ("tenant_id".into(), Value::U64(1)), ("name".into(), Value::Text("good".into())),
        ("score".into(), Value::I64(3)), ("long_value".into(), Value::I64(0)),
        ("ratio".into(), Value::F64(1.5)), ("weight".into(), Value::F64(1.5)),
        ("amount".into(), Value::Decimal(Decimal::ZERO)),
        ("managed_note".into(), Value::Text("old".into())), ("stamp".into(), Value::Text("old".into())),
        ("custom_note".into(), Value::Text("custom".into())),
        ("created_at".into(), Value::Timestamp(Timestamp(0))),
        ("updated_at".into(), Value::Timestamp(Timestamp(0))),
        ("assigned_tenant_id".into(), Value::Null),
    ])
}
fn value(name: &str, input: &Json) -> Value {
    match input {
        Json::Null => Value::Null,
        Json::Bool(value) => Value::Bool(*value),
        Json::String(value) if name == "amount" => Value::Decimal(Decimal::from_str(value).unwrap()),
        Json::String(value) => Value::Text(value.clone()),
        Json::Number(value) if name == "ratio" || name == "weight" => Value::F64(value.as_f64().unwrap()),
        Json::Number(value) if name == "id" || name.ends_with("_id") => Value::U64(value.as_u64().unwrap()),
        Json::Number(value) => Value::I64(value.as_i64().unwrap()),
        _ => panic!("Unsupported scalar fixture"),
    }
}
fn observe(case: &Json) -> Json {
    let trace = Arc::new(Mutex::new(Vec::new()));
    let user_context = domain::module().into_context().with_active_root("Tenant", 1)
        .with_context_fix_resolver(Resolver { trace: trace.clone(), mode: case["resolver"].as_str().unwrap().into() });
    let mut fields = if case["sparse"] == true { BTreeMap::new() } else { base() };
    for (name, input) in case["values"].as_object().unwrap() { fields.insert(name.clone(), value(name, input)); }
    let mut values = EntityValues::from(fields.clone());
    let status = match case["status"].as_str().unwrap() {
        "create" => CheckObjectStatus::Create, "update" => CheckObjectStatus::Update,
        "unknown" => CheckObjectStatus::Unknown, _ => panic!("Unknown fixture status"),
    };
    let dirty: Option<BTreeSet<String>> = case["dirty"].as_array()
        .map(|names| names.iter().map(|v| v.as_str().unwrap().into()).collect());
    let location = ObjectLocation::root().member("probe_list").element(2);
    let mut findings = CheckResults::new();
    let checker = ProbeChecker::new(Logic { trace: trace.clone(), action: case["action"].as_str().unwrap().into(),
        custom: case["custom"] == true });
    match case["mode"].as_str().unwrap() {
        "typed" => {
            let mut entity = Probe::from_compact_row(CompactRow::from_map(fields)).unwrap();
            if let Some(dirty) = dirty { entity.set_checker_dirty_fields(dirty, &entity.clone().into_values()); }
            checker.check_and_fix_typed(&user_context, &mut entity, status, &location, &mut findings);
            values = entity.into_values().into();
        }
        "finalized" => checker.check_fixed_values(&user_context, &values, &location, &mut findings),
        "erased" => {
            values.insert("__teaql_object_status".into(), status.into());
            if let Some(dirty) = dirty { values.insert("_dirty_fields".into(), Value::List(dirty.into_iter().map(Value::Text).collect())); }
            if let Some(loaded) = case["loaded"].as_array() {
                values.insert("_loaded_fields".into(), Value::List(loaded.iter().map(|v| Value::Text(v.as_str().unwrap().into())).collect()));
            }
            let adapter = TypedEntityChecker::<Probe,_>::new(checker);
            if let Some(changed) = case["effective"].as_bool() {
                adapter.check_and_fix_for_mutation(&user_context, &mut values, &location, &mut findings, changed);
            } else { adapter.check_and_fix(&user_context, &mut values, &location, &mut findings); }
        }
        _ => panic!("Unknown fixture mode"),
    }
    let named: BTreeMap<String, Json> = values.iter().map(|(k,v)| (k.clone(), v.to_json_value())).collect();
    json!({"id": case["id"], "values": named, "trace": trace.lock().unwrap().clone(),
        "managed": checker_managed(), "findings": findings.iter()
            .map(|v|v.to_wire(JsonFieldNamingProfile::CamelCase)).collect::<Vec<_>>()})
}
fn checker_managed() -> &'static [&'static str] {
    ProbeChecker::default().managed_context_fields()
}
fn main() {
    let input = include_str!(env!("TEAQL_GENERATED_CHECKER_CASES"));
    let corpus: Json = serde_json::from_str(input).unwrap();
    println!("{}", json!({"input": input, "cases": corpus["cases"].as_array().unwrap()
        .iter().map(observe).collect::<Vec<_>>()}));
}
