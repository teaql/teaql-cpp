use serde_json::{Value as Json, json};
use std::{io::{self, BufRead}, panic::{catch_unwind, AssertUnwindSafe}};
use teaql_core::{EntityDescriptor, EntitySymbols, EntityTypeId, FieldSlot, ModelSymbols, TeaqlEntity, Value};
use teaql_runtime::{EntityKey, EntityRuntimeState, InMemoryMetadataStore, MetadataStore, LedgerEntity};

static MODEL: ModelSymbols = ModelSymbols { entities: &["Item", "Peer"] };
static OTHER: ModelSymbols = ModelSymbols { entities: &["Item", "Peer"] };
static A: EntitySymbols = EntitySymbols { model:&MODEL, entity:EntityTypeId(0),
    fields:&["customer", "customer_id", "id", "quantity", "version"], relations:&["children"] };
static B: EntitySymbols = EntitySymbols { model:&OTHER, entity:EntityTypeId(0),
    fields:A.fields, relations:A.relations };
static C: EntitySymbols = EntitySymbols { model:&MODEL, entity:EntityTypeId(0),
    fields:A.fields, relations:A.relations };
static PEER: EntitySymbols = EntitySymbols { model:&MODEL, entity:EntityTypeId(1), fields:A.fields, relations:&[] };
static BAD: EntitySymbols = EntitySymbols { model:&MODEL, entity:EntityTypeId(0), fields:&["#bad"], relations:&[] };
static INVALID: EntitySymbols = EntitySymbols { model:&MODEL, entity:EntityTypeId(99), fields:&[], relations:&[] };
macro_rules! entity {
    ($type:ident, $name:literal, $symbols:ident) => {
        struct $type;
        impl TeaqlEntity for $type {
            const ENTITY_NAME: &'static str = $name;
            fn symbols() -> Option<&'static EntitySymbols> { Some(&$symbols) }
            fn entity_descriptor() -> EntityDescriptor { EntityDescriptor::new($name).symbols(&$symbols) }
        }
    }
}
entity!(TypeA, "Item", A);
entity!(TypeB, "Item", B);
entity!(TypeC, "Item", C);
entity!(TypePeer, "Peer", PEER);
struct StateView(EntityRuntimeState);
impl TeaqlEntity for StateView {
    const ENTITY_NAME: &'static str = "Item";
    fn entity_descriptor() -> EntityDescriptor { EntityDescriptor::new("Item") }
}
impl teaql_core::Entity for StateView {
    fn from_compact_row(_:teaql_core::CompactRow) -> Result<Self,teaql_core::EntityError> {
        Err(teaql_core::EntityError::new("Item","Not a materialization fixture"))
    }
    fn into_values(self) -> teaql_core::MutationValues { teaql_core::MutationValues::new() }
}
impl LedgerEntity for StateView {
    fn entity_runtime_state(&self) -> Option<EntityRuntimeState> { Some(self.0.clone()) }
}
fn symbols(name:&str) -> &'static EntitySymbols {
    match name { "a"=>&A,"b"=>&B,"c"=>&C,"peer"=>&PEER,"bad"=>&BAD,"invalid"=>&INVALID,_=>panic!("Unknown owner") }
}
fn owner(value:Option<&EntitySymbols>) -> Json {
    match value { None=>Json::Null,Some(s)=>json!(if std::ptr::eq(s,&A) {"a"} else if std::ptr::eq(s,&B) {"b"}
        else if std::ptr::eq(s,&C) {"c"} else if std::ptr::eq(s,&PEER) {"peer"} else if std::ptr::eq(s,&BAD) {"bad"} else {"invalid"}) }
}
fn key(input:&Json) -> EntityKey {
    let id = input["id"].as_u64().unwrap();
    match input["key"].as_str().unwrap() {
        "named"=>EntityKey::new("Item",id),"a"=>EntityKey::for_type::<TypeA>(id),
        "b"=>EntityKey::for_type::<TypeB>(id),"c"=>EntityKey::for_type::<TypeC>(id),
        "peer"=>EntityKey::for_type::<TypePeer>(id),_=>panic!("Unknown key")
    }
}
fn value(input:&Json) -> Value {
    match input { Json::Null=>Value::Null,Json::String(s)=>Value::Text(s.clone()),
        Json::Number(n)=>Value::I64(n.as_i64().unwrap()),_=>panic!("Unknown value") }
}
fn panic_text(p:Box<dyn std::any::Any + Send>) -> String {
    if let Some(s)=p.downcast_ref::<String>() {s.clone()} else if let Some(s)=p.downcast_ref::<&str>() {s.to_string()} else {panic!("Non-text panic")}
}
fn ledger(input:&Json) -> Json {
    let states=[EntityRuntimeState::default(),EntityRuntimeState::default()];
    let mut steps=Vec::new();
    for action in input["actions"].as_array().unwrap() {
        let state=&states[action["state"].as_u64().unwrap() as usize];
        let result=catch_unwind(AssertUnwindSafe(|| {
            let op=action["op"].as_str().unwrap();
            if op=="set" {state.set(key(action),action["field"].as_str().unwrap(),value(&action["value"]));}
            else if op=="slot" {state.set_slot(key(action),symbols(action["owner"].as_str().unwrap()),FieldSlot(action["slot"].as_u64().unwrap() as u32),value(&action["value"]));}
            else if op=="get_slot" {return json!(state.get_slot(&key(action),symbols(action["owner"].as_str().unwrap()),FieldSlot(action["slot"].as_u64().unwrap() as u32)).map(|v|format!("{v:?}")));}
            else if op=="push" {state.push_change_set();}
            else if op=="pop" {return json!(state.pop_change_set().map(|c|format!("{c:?}")));}
            else if op=="clear" {state.clear_current_change_set();}
            else if op=="commit" {state.clear_committed();}
            else if op=="new" {state.mark_as_new(key(action));}
            else if op=="delete" {state.mark_as_delete(key(action));}
            else if op=="recover" {state.mark_as_recover(key(action));}
            else if op=="compose" {return match StateView(states[0].clone()).include_pending_mutations_from(&StateView(states[1].clone())) {Ok(())=>Json::Null,Err(e)=>json!({"error":e.to_string(),"debug":format!("{e:?}")})};}
            else {panic!("Unknown operation");}
            Json::Null
        }));
        let result=match result {Ok(v)=>v,Err(p)=>json!({"panic":panic_text(p)})};
        let observations=states.iter().map(|s| {
            let changes=s.current_change_set();
            let owners=changes.changes().iter().map(|(k,v)|json!([format!("{k:?}"),owner(k.symbols()),owner(v.symbols())])).collect::<Vec<_>>();
            json!({"changes":format!("{changes:?}"),"pretty":format!("{changes:#?}"),"owners":owners,
                "new":s.new_keys().iter().map(|k|format!("{k:?}")).collect::<Vec<_>>(),
                "deleted":s.deleted_keys().iter().map(|k|format!("{k:?}")).collect::<Vec<_>>(),
                "recovered":s.recovered_keys().iter().map(|k|format!("{k:?}")).collect::<Vec<_>>()})
        }).collect::<Vec<_>>();
        steps.push(json!({"result":result,"states":observations}));
    }
    json!({"id":input["id"],"steps":steps})
}
fn descriptor(value:Option<&EntityDescriptor>) -> Json {
    value.map(|v|json!({"name":v.name,"table":v.table_name,"owner":owner(v.symbols)})).unwrap_or(Json::Null)
}
fn registry_state(store:&InMemoryMetadataStore) -> Json {
    json!({"named":[descriptor(store.entity("Item")),descriptor(store.entity("Peer")),descriptor(store.entity("Alias"))],
        "indexed":(["a","b","c","peer","bad","invalid"].iter().map(|n|descriptor(store.entity_by_symbols(symbols(n)))).collect::<Vec<_>>())})
}
fn registry(input:&Json) -> Json {
    let mut store=InMemoryMetadataStore::new();
    let mut steps=Vec::new();
    for action in input["actions"].as_array().unwrap() {
        let result=catch_unwind(AssertUnwindSafe(|| {
            match action["op"].as_str().unwrap() {
                "register"=> {
                    let mut d=EntityDescriptor::new(action["name"].as_str().unwrap()).table_name(action["table"].as_str().unwrap());
                    if let Some(name)=action["owner"].as_str() {
                        if action["checked"]==true {d=d.symbols(symbols(name));} else {d.symbols=Some(symbols(name));}
                    }
                    store.register(d);
                },
                "unbind"=>store.register(EntityDescriptor::new("Item").table_name("unbound")),
                "clone"=>return registry_state(&store.clone()),
                _=>panic!("Unknown registry operation")
            }
            Json::Null
        }));
        steps.push(json!({"result":match result {Ok(v)=>v,Err(p)=>json!({"panic":panic_text(p)})},"registry":registry_state(&store)}));
    }
    json!({"id":input["id"],"steps":steps})
}
fn main() {
    std::panic::set_hook(Box::new(|_|{}));
    for line in io::stdin().lock().lines() {
        let input:Json=serde_json::from_str(&line.unwrap()).unwrap();
        let output=if input["kind"]=="ledger" {ledger(&input)} else {registry(&input)};
        println!("{output}");
    }
}
