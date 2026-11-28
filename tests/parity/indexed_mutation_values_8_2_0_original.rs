use serde_json::{json, Value as J};
use std::{collections::BTreeMap, io::{self, BufRead}, panic::{catch_unwind, AssertUnwindSafe}};
use teaql_core::{DataType, EntitySymbols, EntityTypeId, FieldSlot, ModelSymbols, MutationField, MutationValues, Value};

static MODEL: ModelSymbols = ModelSymbols { entities: &["Item"] };
static FIRST: EntitySymbols = EntitySymbols { model: &MODEL, entity: EntityTypeId(0), fields: &["id", "name", "payload"], relations: &[] };
static SECOND: EntitySymbols = EntitySymbols { model: &MODEL, entity: EntityTypeId(0), fields: &["id", "name", "payload"], relations: &[] };
fn layout(index: &J) -> &'static EntitySymbols { if index == 0 { &FIRST } else { &SECOND } }
fn value(input: &J) -> Value {
    match input["kind"].as_str().unwrap() {
        "null" => Value::Null,
        "typed_null" => Value::TypedNull(DataType::Text),
        "i64" => Value::I64(input["value"].as_str().unwrap().parse().unwrap()),
        "u64" => Value::U64(input["value"].as_str().unwrap().parse().unwrap()),
        "text" => Value::Text(input["value"].as_str().unwrap().to_owned()),
        "bool" => Value::Bool(input["value"].as_bool().unwrap()),
        "nan" => Value::F64(f64::NAN),
        "list" => Value::List(input["value"].as_array().unwrap().iter().map(value).collect()),
        "object" => Value::Object(input["value"].as_object().unwrap().iter().map(|(k,v)|(k.clone(),value(v))).collect()),
        _ => panic!("Invalid fixture kind"),
    }
}
fn entries<'a>(items: impl Iterator<Item=(&'a str, &'a Value)>) -> J {
    json!(items.map(|(k,v)|json!([k,format!("{v:?}")])).collect::<Vec<_>>())
}
fn construct(input: &J) -> MutationValues {
    let mut values = if input["layout"].is_null() { MutationValues::new() }
        else { MutationValues::indexed_with_capacity(layout(&input["layout"]), input["capacity"].as_u64().unwrap() as usize) };
    if let Some(items) = input["entries"].as_array() {
        for item in items { values.insert_named(item[0].as_str().unwrap(),value(&item[1])); }
    }
    values
}
fn action(values: &mut MutationValues, input: &J) -> J {
    let name = || input["name"].as_str().unwrap();
    let optional = |v: Option<&Value>| v.map(|v|format!("{v:?}")).map_or(J::Null,J::from);
    match input["op"].as_str().unwrap() {
        "insert" => json!(values.insert_named(name(), value(&input["value"])).map(|v|format!("{v:?}"))),
        "slot" => json!(values.insert_slot(layout(&input["layout"]), FieldSlot(input["slot"].as_u64().unwrap() as u32), value(&input["value"])).map(|v|format!("{v:?}"))),
        "field" => {
            let field = if input["layout"].is_null() { MutationField::from(name()) }
                else { MutationField::Fixed(layout(&input["layout"]),FieldSlot(input["slot"].as_u64().unwrap() as u32)) };
            json!(values.insert_field(field,value(&input["value"])).map(|v|format!("{v:?}")))
        },
        "remove" => json!(values.remove(name()).map(|v|format!("{v:?}"))),
        "get" => optional(values.get(name())),
        "get_slot" => optional(values.get_slot(layout(&input["layout"]),FieldSlot(input["slot"].as_u64().unwrap() as u32))),
        "contains" => json!(values.contains_key(name())),
        "bind" => { values.bind_symbols(layout(&input["layout"])); J::Null },
        "legacy_read" => entries(values.iter().map(|(k,v)|(k.as_str(),v))),
        "legacy_write" => {
            let map: &mut BTreeMap<String,Value> = values;
            json!(map.insert(name().to_owned(), value(&input["value"])).map(|v|format!("{v:?}")))
        },
        "clone" => {
            let copied = values.clone_with_capacity(input["extra"].as_u64().unwrap() as usize);
            json!({"debug":format!("{copied:?}"),"pretty":format!("{copied:#?}"),"equal":*values==copied})
        },
        "copy_map" => {
            let map: BTreeMap<String,Value> = values.clone().into();
            entries(map.iter().map(|(k,v)|(k.as_str(),v)))
        },
        "into_map" => {
            let map: BTreeMap<String,Value> = std::mem::take(values).into();
            entries(map.iter().map(|(k,v)|(k.as_str(),v)))
        },
        "into_fields" => json!(std::mem::take(values).into_fields().map(|(field,v)|json!([format!("{field:?}"),format!("{v:?}")])).collect::<Vec<_>>()),
        "row" => entries(values.to_compact_row().iter().map(|(k,v)|(k.as_str(),v))),
        "merge" => { values.merge(construct(&input["other"])); J::Null },
        "field_name" => {
            let field = MutationField::Fixed(layout(&input["layout"]),FieldSlot(input["slot"].as_u64().unwrap() as u32));
            json!(field.name())
        },
        _ => panic!("Invalid fixture operation"),
    }
}
fn observe(input: J) -> J {
    let mut values = construct(&input);
    let mut steps = vec![];
    for item in input["actions"].as_array().unwrap() {
        let result = match catch_unwind(AssertUnwindSafe(||action(&mut values,item))) {
            Ok(value) => json!({"value":value}),
            Err(error) => {
                let message = error.downcast_ref::<&str>().map(|s|(*s).to_owned())
                    .or_else(||error.downcast_ref::<String>().cloned()).unwrap();
                json!({"error":message})
            },
        };
        steps.push(json!({"outcome":result,"len":values.len(),"empty":values.is_empty(),
            "layout":values.symbols().map(|s|if std::ptr::eq(s,&FIRST){0}else{1}),
            "debug":format!("{values:?}"),"pretty":format!("{values:#?}"),
            "entries":entries(values.named_entries()),
            "fields":values.fields().map(|(f,v)|json!([format!("{f:?}"),format!("{v:?}")])).collect::<Vec<_>>() }));
    }
    json!({"case":input["case"],"steps":steps})
}
fn main() {
    std::panic::set_hook(Box::new(|_|{}));
    for line in io::stdin().lock().lines() {
        println!("{}",observe(serde_json::from_str(&line.unwrap()).unwrap()));
    }
}
