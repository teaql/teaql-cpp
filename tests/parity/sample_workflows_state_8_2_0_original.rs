//! Current unchanged generated sample-state helper and reference selection.
use domain::{IntoU64,SampleDataPlan,SampleDataScale,SampleDataState};
use serde_json::{Value,json};
use std::collections::HashSet;
mod fixture_value {
use serde_json::Value as Json;
use teaql_core::{DataType, Value};
pub fn value(input: &Json) -> Value {
    let data = &input["value"];
    match input["kind"].as_str().unwrap() {
        "null" => Value::Null,
        "typed_null" => Value::TypedNull(DataType::Text),
        "text" => Value::Text(data.as_str().unwrap().into()),
        "bool" => Value::Bool(data.as_bool().unwrap()),
        "i64" => Value::I64(data.as_str().unwrap().parse().unwrap()),
        "u64" => Value::U64(data.as_str().unwrap().parse().unwrap()),
        "f64" => Value::F64(data.as_str().unwrap().parse().unwrap()),
        "decimal" => Value::Decimal(data.as_str().unwrap().parse().unwrap()),
        "date" => Value::Date(
            Value::Text(data.as_str().unwrap().into())
                .try_date()
                .unwrap(),
        ),
        "timestamp" => Value::Timestamp(teaql_core::time::Timestamp(
            data.as_str().unwrap().parse().unwrap(),
        )),
        "json" => Value::Json(data.clone()),
        "list" => Value::List(data.as_array().unwrap().iter().map(value).collect()),
        "object" => Value::Object(
            data.as_object()
                .unwrap()
                .iter()
                .map(|(k, v)| (k.clone(), value(v)))
                .collect(),
        ),
        _ => panic!("unknown value fixture"),
    }
}

}
fn name(value:&Value)->&'static str {
    match value.as_str().unwrap(){"person"=>"person","Person"=>"Person","orders"=>"orders","platform"=>"platform",""=>"",_=>panic!("Unknown sample reference key")}
}
fn observe(input:&Value)->Value {
    let scale=match input["scale"].as_str().unwrap(){"Tiny"=>SampleDataScale::Tiny,"Small"=>SampleDataScale::Small,_=>SampleDataScale::Medium};
    let mut state=SampleDataState::new(SampleDataPlan{scale,seed:input["seed"].as_u64().unwrap()});
    for item in input["references"].as_array().unwrap(){state.add_reference(name(&item[0]),item[1].as_u64().unwrap());}
    for item in input["generated"].as_array().unwrap(){state.record_generated(name(item));}
    for item in input["skipped"].as_array().unwrap(){state.record_skipped(name(&item[0]),item[1].as_str().unwrap().into());}
    let mut picks=Vec::new();
    for item in input["picks"].as_array().unwrap(){
        let entity=name(&item["entity"]);let salt=item["salt"].as_u64().unwrap() as usize;
        let used:HashSet<u64>=item["used"].as_array().unwrap().iter().map(|v|v.as_u64().unwrap()).collect();
        picks.push(json!({"ids":state.ids(entity),"pick":state.pick_id(entity,salt),"unused":state.pick_unused_id(entity,salt,&used)}));
    }
    let references=state.references.clone();let seed=state.plan.seed;let scale=format!("{:?}",state.plan.scale);
    let report=state.into_report();
    let converted:Vec<u64>=input["values"].as_array().unwrap().iter().map(|v|{
        if v.is_null(){None::<&teaql_core::Value>.into_u64()}else{Some(&fixture_value::value(v)).into_u64()}
    }).collect();
    json!({"scale":scale,"seed":seed,"references":references,"picks":picks,"generated":report.generated,
        "skipped":report.skipped.iter().map(|v|json!({"entity":v.entity,"reason":v.reason})).collect::<Vec<_>>(),"converted":converted})
}
fn main(){
    let input=include_str!(env!("TEAQL_SAMPLE_WORKFLOWS_CASES"));let corpus:Value=serde_json::from_str(input).unwrap();
    let cases:Vec<_>=corpus["cases"].as_array().unwrap().iter().filter(|case|case["kind"]=="state")
        .map(|case|json!({"id":case["id"],"value":observe(&case["input"])})).collect();
    let small=SampleDataPlan::small();
    println!("{}",json!({"input":input,"scope":"state","cases":cases,"default_plan":{"scale":format!("{:?}",small.scale),"seed":small.seed}}));
}
