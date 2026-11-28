use serde_json::{Value as Json, json};
use std::{io::{self, BufRead}, panic::{catch_unwind, AssertUnwindSafe}, sync::{Arc, Mutex}};
use teaql_core::{CompactRow, DataType, Entity, EntityDescriptor, EntityError, EntitySymbols,
    EntityTypeId, ModelSymbols, MutationValues, PropertyDescriptor, RelationDescriptor,
    TeaqlEntity, Value};
use teaql_runtime::{Checker, CheckObjectStatus, CheckResult, CheckResults, EntityKey,
    EntityValues, MutationOperation, MutationOperationKind, MutationPlan, ObjectLocation,
    TypedChecker, TypedEntityChecker, UserContext};

static MODEL: ModelSymbols = ModelSymbols { entities: &["Item", "Customer"] };
static SYMBOLS: EntitySymbols = EntitySymbols { model: &MODEL, entity: EntityTypeId(0),
    fields: &["customer", "customer_id", "display_name", "id", "version"], relations: &[] };

#[derive(Clone)]
struct Item { id: u64, display_name: Option<String> }
impl TeaqlEntity for Item {
    const ENTITY_NAME: &'static str = "Item";
    fn symbols() -> Option<&'static EntitySymbols> { Some(&SYMBOLS) }
    fn entity_descriptor() -> EntityDescriptor {
        EntityDescriptor::new("Item").symbols(&SYMBOLS)
            .property(PropertyDescriptor::new("id", DataType::U64).id().not_null())
            .property(PropertyDescriptor::new("display_name", DataType::Text))
            .property(PropertyDescriptor::new("version", DataType::I64).version())
            .property(PropertyDescriptor::new("customer_id", DataType::U64))
    }
}
impl Entity for Item {
    fn from_compact_row(row: CompactRow) -> Result<Self, EntityError> {
        Ok(Self { id: row.get("id").and_then(Value::try_u64).unwrap_or(1),
            display_name: row.get("display_name").and_then(Value::try_text).map(str::to_owned) })
    }
    fn into_values(self) -> MutationValues {
        let mut values = MutationValues::indexed(&SYMBOLS);
        values.insert_named("id", Value::U64(self.id));
        values.insert_named("display_name", self.display_name.map(Value::Text).unwrap_or(Value::Null));
        values
    }
}

#[derive(Default)]
struct Evidence { fixes:u64, checks:u64, finalized:u64, bound:bool }
struct Logic { action:String, evidence:Arc<Mutex<Evidence>> }
impl TypedChecker<Item> for Logic {
    fn separate_fix_and_check(&self) -> bool { true }
    fn fix_typed(&self, _: &UserContext, item:&mut Item, _:CheckObjectStatus,
        _: &ObjectLocation, _: &mut CheckResults) {
        self.evidence.lock().unwrap().fixes += 1;
        match self.action.as_str() {
            "fix" => item.display_name = Some("fixed".into()),
            "throw" => panic!("Customer Fix failed"), _ => {}
        }
    }
    fn check_typed(&self, _: &UserContext, _: &Item, _:CheckObjectStatus,
        _: &ObjectLocation, _: &mut CheckResults, _:bool) {
        self.evidence.lock().unwrap().checks += 1;
    }
    fn check_and_fix_typed(&self, _: &UserContext, _: &mut Item, _:CheckObjectStatus,
        _: &ObjectLocation, _: &mut CheckResults) {}
    fn check_fixed_values(&self, _: &UserContext, values:&EntityValues,
        location:&ObjectLocation, results:&mut CheckResults) {
        let mut evidence = self.evidence.lock().unwrap();
        evidence.finalized += 1;
        evidence.bound = values.symbols().is_some_and(|value| std::ptr::eq(value, &SYMBOLS));
        if self.action == "reject" {
            results.push(CheckResult::required(location.clone().member("display_name")));
        }
    }
}

fn values(input:&Json) -> MutationValues {
    let mut values = if input["indexed"] == true { MutationValues::indexed(&SYMBOLS) }
        else { MutationValues::new() };
    values.insert_named("id", Value::U64(1));
    if input["present"] == true {
        values.insert_named("display_name", input["value"].as_str().map(|s|Value::Text(s.into())).unwrap_or(Value::Null));
    }
    values
}
fn evaluate(input:&Json) -> Json {
    let mut source = values(input);
    if input["kind"] == "plan" {
        let kind = match input["operation"].as_str().unwrap() {
            "Create"=>MutationOperationKind::Create, "Update"=>MutationOperationKind::Update,
            "Delete"=>MutationOperationKind::Delete, "Recover"=>MutationOperationKind::Recover,
            _=>panic!("Unknown operation") };
        let plan = MutationPlan { execution_id:"reviewed".into(), request_key:"Item.saveGraph".into(),
            root_entity_type:"Item".into(), audit_reason:Some("Inspect finalized business fields".into()),
            operations:vec![MutationOperation { kind, entity:EntityKey::for_type::<Item>(1_u64),
                original_version:Some(if input["operation"] == "Recover" {-3} else {3}), changed_values:source.clone() }] };
        source.insert_named("display_name", Value::from("later"));
        return json!({"id":input["id"], "debug":format!("{plan:?}"), "pretty":format!("{plan:#?}"),
            "bound":plan.operations[0].changed_values.symbols().is_some()});
    }
    let mut source: EntityValues = source.into();
    let context = UserContext::new();
    let evidence = Arc::new(Mutex::new(Evidence::default()));
    let adapter = TypedEntityChecker::<Item,_>::new(Logic {
        action:input["action"].as_str().unwrap().into(), evidence:evidence.clone() });
    let mut results = CheckResults::new();
    let location = ObjectLocation::root().member("items").element(2);
    let result = catch_unwind(AssertUnwindSafe(|| {
        if let Some(changed) = input["effective"].as_bool() {
            adapter.check_and_fix_for_mutation(&context, &mut source, &location, &mut results, changed);
        } else { adapter.check_and_fix(&context, &mut source, &location, &mut results); }
    }));
    let panic = result.err().map(|p|p.downcast_ref::<&str>().map(|s|s.to_string())
        .or_else(||p.downcast_ref::<String>().cloned()).unwrap());
    let evidence = evidence.lock().unwrap();
    // The common observation includes an explicit readonly legacy view. Runtime
    // cache allocation is measured independently by the native borrow checks.
    let _ = source.iter().count();
    json!({"id":input["id"], "debug":format!("{source:?}"), "pretty":format!("{source:#?}"),
        "bound":source.symbols().is_some(), "panic":panic, "fixes":evidence.fixes,
        "checks":evidence.checks, "finalized":evidence.finalized, "finalized_bound":evidence.bound,
        "results":results.iter().map(|r|json!({"rule":format!("{:?}",r.rule),
            "path":r.location.model_path(), "message":r.message})).collect::<Vec<_>>()})
}
fn main() {
    std::panic::set_hook(Box::new(|_|{}));
    for line in io::stdin().lock().lines() {
        let input:Json = serde_json::from_str(&line.unwrap()).unwrap();
        println!("{}", evaluate(&input));
    }
}
