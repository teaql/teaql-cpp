use serde_json::{Value as Json,json};
use std::{io::{self,BufRead},panic::{catch_unwind,AssertUnwindSafe}};
use teaql_core::{DataType,EntityDescriptor,EntitySymbols,EntityTypeId,ModelSymbols,PropertyDescriptor,RelationDescriptor};
static MODEL:ModelSymbols=ModelSymbols{entities:&["School","Academy"]};
static A:EntitySymbols=EntitySymbols{model:&MODEL,entity:EntityTypeId(0),fields:&["id","name","version"],relations:&[]};
static B:EntitySymbols=EntitySymbols{model:&MODEL,entity:EntityTypeId(0),fields:A.fields,relations:&[]};
static BAD:EntitySymbols=EntitySymbols{model:&MODEL,entity:EntityTypeId(0),fields:&["#bad"],relations:&[]};
static INVALID:EntitySymbols=EntitySymbols{model:&MODEL,entity:EntityTypeId(99),fields:&[],relations:&[]};
fn base()->EntityDescriptor {
    EntityDescriptor::new("School")
        .property(PropertyDescriptor::new("id",DataType::U64).id().not_null())
        .property(PropertyDescriptor::new("version",DataType::I64).version().not_null())
        .property(PropertyDescriptor::new("name",DataType::Text).column_name("Legacy Name"))
}
fn observe(values:&[Option<EntityDescriptor>;3])->Json {
    let states=values.iter().map(|value|value.as_ref().map(|d|json!({"debug":format!("{d:?}"),"pretty":format!("{d:#?}"),
        "name_lookup":d.property_by_name("name").map(|p|format!("{p:?}")),
        "root":d.inheritance_root().name,"writable":d.writable_properties().map(|p|p.name.clone()).collect::<Vec<_>>()
    }))).collect::<Vec<_>>();
    let shared=values.iter().map(|l|values.iter().map(|r|match(l,r){(Some(l),Some(r))=>Some(std::ptr::eq(&**l,&**r)),_=>None}).collect::<Vec<_>>()).collect::<Vec<_>>();
    let roots=values.iter().map(|l|values.iter().map(|r|match(l,r){(Some(l),Some(r))=>Some(std::ptr::eq(&**l.inheritance_root(),&**r.inheritance_root())),_=>None}).collect::<Vec<_>>()).collect::<Vec<_>>();
    json!({"states":states,"shared":shared,"roots":roots})
}
fn kind(value:&str)->DataType {match value {"I64"=>DataType::I64,"U64"=>DataType::U64,"Text"=>DataType::Text,"Decimal"=>DataType::Decimal,_=>panic!("Unknown type")}}
fn evaluate(input:Json)->Json {
    let mut values=[Some(base()),None,None];
    let before=observe(&values);
    let mut steps=Vec::new();
    for a in input["actions"].as_array().unwrap() {
        let result=catch_unwind(AssertUnwindSafe(|| {
            let target=a["target"].as_u64().unwrap() as usize;
            let op=a["op"].as_str().unwrap();
            if op=="drop" {values[target]=None;return;}
            if op=="new" {values[target]=Some(EntityDescriptor::new(a["value"].as_str().unwrap()));return;}
            if op=="clone" || op=="storage" {
                let source=values[a["source"].as_u64().unwrap() as usize].as_ref().unwrap();
                let value=if op=="clone" {source.clone()} else {source.storage_descriptor()};
                values[target]=Some(value);return;
            }
            let mut d=values[target].as_ref().unwrap().clone();
            d=match op {
                "table"=>d.table_name(a["value"].as_str().unwrap()),
                "service"=>d.data_service(a["value"].as_str().unwrap()),
                "max"=>d.audit_value_max_len(a["value"].as_u64().map(|v|v as usize)),
                "mask"=>d.audit_mask_fields(a["value"].as_array().unwrap().iter().map(|v|v.as_str().unwrap().to_owned()).collect()),
                "child"=>d.inheritance_child("TrainingAcademy","training_table","ID Column"),
                "symbols"=>d.symbols(match a["value"].as_str().unwrap(){"a"=>&A,"b"=>&B,"bad"=>&BAD,"invalid"=>&INVALID,_=>panic!("Unknown symbols")}),
                "property"=> {
                    let mut property=PropertyDescriptor::new(a["name"].as_str().unwrap(),kind(a["kind"].as_str().unwrap())).column_name("");
                    if a["int32"]==true {property=property.int32();}
                    d.property(property)
                },
                "context_property"=>d.property(PropertyDescriptor::new(a["name"].as_str().unwrap(),kind(a["kind"].as_str().unwrap())).context_root(a["value"].as_str().unwrap())),
                "relation"=> {
                    let mut relation=RelationDescriptor::new("orders","Order").local_key("id").foreign_key("School ID").detached().keep_missing();
                    if a["many"]==true {relation=relation.many();}
                    d.relation(relation)
                },
                "inherit"=>d.inherits(values[a["source"].as_u64().unwrap() as usize].as_ref().unwrap().clone()),
                _=>panic!("Unknown operation")
            };
            values[target]=Some(d);
        }));
        let result=match result {Ok(())=>Json::Null,Err(error)=> {
            let message=if let Some(s)=error.downcast_ref::<String>(){s.clone()} else if let Some(s)=error.downcast_ref::<&str>(){s.to_string()} else {panic!("Non-text panic")};
            json!({"panic":message})
        }};
        steps.push(json!({"result":result,"state":observe(&values)}));
    }
    json!({"id":input["id"],"before":before,"steps":steps})
}
fn main() {
    std::panic::set_hook(Box::new(|_|{}));
    for line in io::stdin().lock().lines() {println!("{}",evaluate(serde_json::from_str(&line.unwrap()).unwrap()));}
}
