//! Original whole-crate inherited lookup; no historical binding bridge is applied.
use domain::{Q,DocumentNumber};
use teaql_core::SelectQuery;
use serde_json::{json,Value as Json};
fn observe(input:&Json)->Json {
    let number=match DocumentNumber::new(input["text"].as_str().unwrap()) {
        Ok(value)=>value,Err(error)=>return json!({"error":error}),
    };
    let value=number.as_str().to_owned();
    macro_rules! state {($request:expr) => {{
        json!({"core":format!("{:?}",$request.query()),
            "options":format!("{:?}",$request.query_options()),
            "selection":format!("{:?}",teaql_core::request::QuerySelection::from($request.clone())),
            "converted":format!("{:?}",$request.clone().into_query())})
    }};}
    let request=Q::documents().with_document_number_is(number.clone()).limit(2);
    let manual_state=state!(request);
    let manual:SelectQuery=request.into();
    let mut query=Q::document_by_document_number(number);
    let lookup:SelectQuery=query.clone().into();
    let lookup_state=state!(query);
    query=match input["operation"].as_str().unwrap() {
        "larger"=>query.limit(10),"offset"=>query.skip(2).limit(10),
        "deleted"=>query.with_deleted_rows().limit(10),_=>query,
    };
    let after_state=state!(query);
    let after:SelectQuery=query.into();
    json!({"value":value,"manual":format!("{manual:?}"),"lookup":format!("{lookup:?}"),
        "after":format!("{after:?}"),"manual_state":manual_state,"lookup_state":lookup_state,"after_state":after_state,"rows":[],"scalar":null,"error":null,"logs":[]})
}

fn main() {
    let input=include_str!(env!("TEAQL_BUSINESS_ID_LOOKUP_CASES"));
    let corpus:Json=serde_json::from_str(input).unwrap();
    let cases:Vec<_>=corpus["cases"].as_array().unwrap().iter()
        .filter(|case|case["input"]["entity"]=="document")
        .map(|case|json!({"id":case["id"],"value":observe(&case["input"])})).collect();
    println!("{}",json!({"input":input,"scope":"inherited","cases":cases}));
}
