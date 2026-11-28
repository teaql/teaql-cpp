//! Complete public generated Business-ID values, Checker and E observations.
use domain::{E, Receipt, ReceiptNumber, Ticket, TicketNumber, ValueExpression};
use serde_json::{json, Value as Json};
use std::{collections::BTreeMap, panic::{catch_unwind, AssertUnwindSafe}};
use teaql_core::{CompactRow, Entity, Value};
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
fn business_id_probe(input: &Json) -> Json {
    use domain::{Receipt, ReceiptNumber, ReceiptChecker, Ticket, TicketNumber, TicketChecker};
    use teaql_core::{Entity, CompactRow, eval::LoadState};
    use teaql_runtime::{JsonFieldNamingProfile, BusinessDate, BusinessIdService, InMemoryBusinessIdAllocator,
        BusinessIdEncodingKey, StaticBusinessIdKeyProvider, CheckObjectStatus, TypedChecker,
        ObjectLocation, UserContext};
    let mut context = UserContext::new();
    context.insert_resource(BusinessDate("2026-10-11".parse().unwrap()));
    if let Some(root) = input["root"].as_u64() {
        context = context.with_active_root("Tenant", root);
    }
    if input["service"].as_bool().unwrap() {
        let mut service = BusinessIdService::new(InMemoryBusinessIdAllocator::default());
        if input["key"].as_bool().unwrap() {
            let bytes = std::array::from_fn(|i| i as u8);
            service = service.with_key_provider(StaticBusinessIdKeyProvider::new(
                BusinessIdEncodingKey::new(1, bytes).unwrap()));
        }
        context.set_business_id_service(service);
    }
    macro_rules! evaluate {
        ($entity:ty, $number:ty, $checker:ty, $field:ident, $update:ident, $name:literal) => {{
            let definition = <$number>::definition();
            let factory = match <$number>::new(input["text"].as_str().unwrap()) {
                Ok(value) => json!({"ok":value.as_str(), "debug":format!("{:?}",value)}),
                Err(error) => json!({"error":error}),
            };
            let mut row = std::collections::BTreeMap::new();
            row.insert("id".to_owned(), teaql_core::Value::U64(7));
            row.insert("name".to_owned(), teaql_core::Value::Text("entry".to_owned()));
            row.insert("tenant_id".to_owned(), teaql_core::Value::U64(input["tenant"].as_u64().unwrap()));
            row.insert("version".to_owned(), teaql_core::Value::I64(1));
            row.insert($name.to_owned(), teaql_core::Value::Text(input["before"].as_str().unwrap().to_owned()));
            let mut entity = <$entity>::from_compact_row(CompactRow::from(row)).unwrap();
            if !input["loaded"].as_bool().unwrap() {
                entity.set_load_state(LoadState::Partial(["id".to_owned()].into_iter().collect()));
            }
            if input["dirty"].as_bool().unwrap() {
                let text = input["before"].as_str().unwrap();
                entity.$update(<$number>::new(if text.is_empty() { "dirty" } else { text }).unwrap());
            }
            let mut results = Vec::new();
            let status = if input["update"].as_bool().unwrap() { CheckObjectStatus::Update } else { CheckObjectStatus::Create };
            let location = ObjectLocation::array_root(2).member("account_info");
            <$checker>::default().check_and_fix_typed(&context, &mut entity, status, &location, &mut results);
            let diagnostics: Vec<_> = [JsonFieldNamingProfile::CamelCase, JsonFieldNamingProfile::SnakeCase, JsonFieldNamingProfile::PascalCase]
                .iter().map(|profile| results.iter().map(|result| result.to_wire(*profile)).collect::<Vec<_>>()).collect();
            json!({"factory":factory,"definition":{"field":definition.field_name,"profile":definition.profile,
                "prefix":definition.prefix,"namespace":definition.namespace,"split":definition.split_by_date,
                "digits":definition.preserve_digits,"separator":definition.separator},
                "value":entity.$field().as_str(),"loaded":entity.is_loaded($name),
                "tenant":entity.tenant_id(),"diagnostics":diagnostics})
        }};
    }
    if input["entity"].as_str().unwrap() == "receipt" {
        evaluate!(Receipt, ReceiptNumber, ReceiptChecker, receipt_number, update_receipt_number, "receipt_number")
    } else {
        evaluate!(Ticket, TicketNumber, TicketChecker, ticket_number, update_ticket_number, "ticket_number")
    }
}

fn capture(function: impl FnOnce() -> Json) -> Json {
    match catch_unwind(AssertUnwindSafe(function)) {
        Ok(value) => json!({"ok":value}),
        Err(error) => json!({"panic":error.downcast_ref::<String>().cloned()
            .or_else(||error.downcast_ref::<&str>().map(|s|s.to_string())).unwrap()}),
    }
}
fn summary<T: Clone + Into<Value>>(expression: ValueExpression<'_,T>, fallback: T) -> Json {
    let mut callbacks=0;
    let eval=capture(|| match expression.clone().eval() {
        Some(value)=>json!({"present":true,"value":value.into().to_json_value()}),
        None=>json!({"present":false,"value":Json::Null}),
    });
    let unwrap=capture(||expression.clone().unwrap().into().to_json_value());
    let eager=capture(||expression.clone().or_if_null(fallback.clone()).into().to_json_value());
    let lazy=capture(||expression.or_else_if_null(|| {callbacks+=1;fallback.clone()}).into().to_json_value());
    json!({"eval":eval,"unwrap":unwrap,"eager":eager,"lazy":lazy,"callbacks":callbacks})
}
fn row(input: &Json,name: &str)->CompactRow {
    let mut fields=BTreeMap::from([("id".into(),Value::U64(input["id"].as_u64().unwrap())),("version".into(),Value::I64(1))]);
    if input["loaded"]==true {fields.insert(name.into(),fixture_value::value(&input["value"]));}
    CompactRow::from_map(fields)
}
fn expression_observe(input:&Json)->Json {
    if input["model"]=="Receipt" {
        let entity=match Receipt::from_compact_row(row(input,"receipt_number")) {
            Ok(value)=>value,Err(error)=>return json!({"decode_error":error.to_string()}),
        };
        let expression=E::receipt(&entity).get_receipt_number();
        let mut alias=entity.clone();
        let before=summary(expression.clone(),ReceiptNumber::new("fallback").unwrap());
        alias.update_receipt_number(ReceiptNumber::new("replacement").unwrap());
        return json!({"before":before,"captured":summary(expression,ReceiptNumber::new("fallback").unwrap()),
                     "current":summary(E::receipt(&entity).get_receipt_number(),ReceiptNumber::new("fallback").unwrap())});
    }
    if input["model"]=="Ticket" {
        let entity=match Ticket::from_compact_row(row(input,"ticket_number")) {
            Ok(value)=>value,Err(error)=>return json!({"decode_error":error.to_string()}),
        };
        let expression=E::ticket(&entity).get_ticket_number();
        let mut alias=entity.clone();
        let before=summary(expression.clone(),TicketNumber::new("fallback").unwrap());
        alias.update_ticket_number(TicketNumber::new("replacement").unwrap());
        return json!({"before":before,"captured":summary(expression,TicketNumber::new("fallback").unwrap()),
                     "current":summary(E::ticket(&entity).get_ticket_number(),TicketNumber::new("fallback").unwrap())});
    }
    panic!("Unknown Business ID model");
}

fn main() {
    std::panic::set_hook(Box::new(|_| {}));
    let input = include_str!(env!("TEAQL_BUSINESS_ID_VARIANTS_CASES"));
    let corpus: Json = serde_json::from_str(input).unwrap();
    let typed: Vec<_> = corpus["typed"].as_array().unwrap().iter().map(|case|
        json!({"id":case["id"], "value":business_id_probe(&case["input"])})).collect();
    let expression: Vec<_> = corpus["expression"].as_array().unwrap().iter().map(|case|
        json!({"id":case["id"], "value":expression_observe(&case["input"])})).collect();
    println!("{}", json!({"input":input, "typed":typed, "expression":expression}));
}
