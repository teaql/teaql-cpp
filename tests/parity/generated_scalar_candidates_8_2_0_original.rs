extern crate teaql_runtime;
use domain::Q;
use serde_json::{json,Value as Json};
use std::{future::Future,sync::Arc,task::{Context,Poll,Wake,Waker}};
use teaql_core::{Entity,SelectQuery};
fn wait<T>(future:impl Future<Output=T>)->T {
    struct NoWake;
    impl Wake for NoWake {fn wake(self:Arc<Self>) {}}
    let mut future=std::pin::pin!(future);let waker=Waker::from(Arc::new(NoWake));
    let mut context=Context::from_waker(&waker);
    loop {if let Poll::Ready(value)=future.as_mut().poll(&mut context){return value;}}
}
fn apply(request:domain::DocumentRequest,kind:&str,index:usize,negative:bool)->domain::DocumentRequest {
    match(kind,index,negative) {
        ("text",0,false)=>request.with_choice_text_is_red(),
        ("text",0,true)=>request.with_choice_text_is_not_red(),
        ("text",1,false)=>request.with_choice_text_is_blue(),
        ("text",1,true)=>request.with_choice_text_is_not_blue(),
        ("text",2,false)=>request.with_choice_text_is_null(),
        ("text",2,true)=>request.with_choice_text_is_not_null(),
        ("text",3,false)=>request.with_choice_text_is_unknown(),
        ("text",3,true)=>request.with_choice_text_is_known(),
        ("text",4,false)=>request.with_choice_text_is_known(),
        ("text",4,true)=>request.with_choice_text_is_unknown(),
        ("integer",0,false)=>request.with_choice_integer_is_value_1(),
        ("integer",0,true)=>request.with_choice_integer_is_not_value_1(),
        ("integer",1,false)=>request.with_choice_integer_is_value_2(),
        ("integer",1,true)=>request.with_choice_integer_is_not_value_2(),
        ("integer",2,false)=>request.with_choice_integer_is_value_3(),
        ("integer",2,true)=>request.with_choice_integer_is_not_value_3(),
        ("integer",3,false)=>request.with_choice_integer_is_unknown(),
        ("integer",3,true)=>request.with_choice_integer_is_known(),
        ("integer",4,false)=>request.with_choice_integer_is_known(),
        ("integer",4,true)=>request.with_choice_integer_is_unknown(),
        ("nullable_integer",0,false)=>request.with_choice_nullable_integer_is_value_1(),
        ("nullable_integer",0,true)=>request.with_choice_nullable_integer_is_not_value_1(),
        ("nullable_integer",1,false)=>request.with_choice_nullable_integer_is_value_2(),
        ("nullable_integer",1,true)=>request.with_choice_nullable_integer_is_not_value_2(),
        ("nullable_integer",2,false)=>request.with_choice_nullable_integer_is_null(),
        ("nullable_integer",2,true)=>request.with_choice_nullable_integer_is_not_null(),
        ("nullable_integer",3,false)=>request.with_choice_nullable_integer_is_unknown(),
        ("nullable_integer",3,true)=>request.with_choice_nullable_integer_is_known(),
        ("nullable_integer",4,false)=>request.with_choice_nullable_integer_is_known(),
        ("nullable_integer",4,true)=>request.with_choice_nullable_integer_is_unknown(),
        ("number",0,false)=>request.with_choice_number_is_value_1_5(),
        ("number",0,true)=>request.with_choice_number_is_not_value_1_5(),
        ("number",1,false)=>request.with_choice_number_is_value_2_5(),
        ("number",1,true)=>request.with_choice_number_is_not_value_2_5(),
        ("number",2,false)=>request.with_choice_number_is_unknown(),
        ("number",2,true)=>request.with_choice_number_is_known(),
        ("number",3,false)=>request.with_choice_number_is_known(),
        ("number",3,true)=>request.with_choice_number_is_unknown(),
        ("double",0,false)=>request.with_choice_double_is_value_1_5(),
        ("double",0,true)=>request.with_choice_double_is_not_value_1_5(),
        ("double",1,false)=>request.with_choice_double_is_value_2_5(),
        ("double",1,true)=>request.with_choice_double_is_not_value_2_5(),
        ("double",2,false)=>request.with_choice_double_is_unknown(),
        ("double",2,true)=>request.with_choice_double_is_known(),
        ("double",3,false)=>request.with_choice_double_is_known(),
        ("double",3,true)=>request.with_choice_double_is_unknown(),
        ("date",0,false)=>request.with_choice_date_is_value_2026_10_01(),
        ("date",0,true)=>request.with_choice_date_is_not_value_2026_10_01(),
        ("date",1,false)=>request.with_choice_date_is_value_2026_10_02(),
        ("date",1,true)=>request.with_choice_date_is_not_value_2026_10_02(),
        ("date",2,false)=>request.with_choice_date_is_unknown(),
        ("date",2,true)=>request.with_choice_date_is_known(),
        ("date",3,false)=>request.with_choice_date_is_known(),
        ("date",3,true)=>request.with_choice_date_is_unknown(),
        ("timestamp",0,false)=>request.with_choice_timestamp_is_value_2026_10_01(),
        ("timestamp",0,true)=>request.with_choice_timestamp_is_not_value_2026_10_01(),
        ("timestamp",1,false)=>request.with_choice_timestamp_is_value_2026_10_02(),
        ("timestamp",1,true)=>request.with_choice_timestamp_is_not_value_2026_10_02(),
        ("timestamp",2,false)=>request.with_choice_timestamp_is_unknown(),
        ("timestamp",2,true)=>request.with_choice_timestamp_is_known(),
        ("timestamp",3,false)=>request.with_choice_timestamp_is_known(),
        ("timestamp",3,true)=>request.with_choice_timestamp_is_unknown(),
        ("boolean",0,false)=>request.with_choice_boolean_is_true(),
        ("boolean",0,true)=>request.with_choice_boolean_is_not_true(),
        ("boolean",1,false)=>request.with_choice_boolean_is_false(),
        ("boolean",1,true)=>request.with_choice_boolean_is_not_false(),
        ("boolean",2,false)=>request.with_choice_boolean_is_unknown(),
        ("boolean",2,true)=>request.with_choice_boolean_is_known(),
        ("boolean",3,false)=>request.with_choice_boolean_is_known(),
        ("boolean",3,true)=>request.with_choice_boolean_is_unknown(),
        _=>panic!("Unknown bound scalar candidate"),
    }
}
fn target_projection(request:domain::DocumentRequest,kind:&str)->domain::DocumentRequest {
    match kind {
        "text"=>request.unselect_choice_integer().unselect_choice_nullable_integer().unselect_choice_number().unselect_choice_double().unselect_choice_date().unselect_choice_timestamp().unselect_choice_boolean(),
        "integer"=>request.unselect_choice_text().unselect_choice_nullable_integer().unselect_choice_number().unselect_choice_double().unselect_choice_date().unselect_choice_timestamp().unselect_choice_boolean(),
        "nullable_integer"=>request.unselect_choice_text().unselect_choice_integer().unselect_choice_number().unselect_choice_double().unselect_choice_date().unselect_choice_timestamp().unselect_choice_boolean(),
        "number"=>request.unselect_choice_text().unselect_choice_integer().unselect_choice_nullable_integer().unselect_choice_double().unselect_choice_date().unselect_choice_timestamp().unselect_choice_boolean(),
        "double"=>request.unselect_choice_text().unselect_choice_integer().unselect_choice_nullable_integer().unselect_choice_number().unselect_choice_date().unselect_choice_timestamp().unselect_choice_boolean(),
        "date"=>request.unselect_choice_text().unselect_choice_integer().unselect_choice_nullable_integer().unselect_choice_number().unselect_choice_double().unselect_choice_timestamp().unselect_choice_boolean(),
        "timestamp"=>request.unselect_choice_text().unselect_choice_integer().unselect_choice_nullable_integer().unselect_choice_number().unselect_choice_double().unselect_choice_date().unselect_choice_boolean(),
        "boolean"=>request.unselect_choice_text().unselect_choice_integer().unselect_choice_nullable_integer().unselect_choice_number().unselect_choice_double().unselect_choice_date().unselect_choice_timestamp(),
        _=>panic!("Unknown scalar projection"),
    }
}
fn observe(case:&Json,group:&Json)->Json {
    let input=&case["input"];
    let mut user_context=wait(domain::service_runtime(domain::ServiceRuntimeConfig {database_url:":memory:".into()})).unwrap().with_active_root("Tenant",1);
    let executor=user_context.require_resource::<domain::DataServiceMutationExecutor>().unwrap().clone();
    executor.connection().lock().unwrap().execute_batch(group["sql"].as_str().unwrap()).unwrap();
    user_context.disable_sql_log();if input["logging"]==true {user_context.enable_select_sql_log();}
    let mut request=if input["minimal"]==true {Q::documents_minimal()} else {Q::documents()};
    if input["minimal"]!=true {request=target_projection(request,case["kind"].as_str().unwrap());}
    for step in input["steps"].as_array().unwrap() {
        request=apply(request,case["kind"].as_str().unwrap(),step["index"].as_u64().unwrap() as usize,step["negative"]==true);
    }
    request=request.order_by_id_asc();let query:SelectQuery=request.clone().into();
    let filter=query.filter.as_ref().map(|value|format!("{value:?}"));
    let result=wait(request.comment("what: qualify scalar candidates").purpose("why: compare source runtime candidates").execute_for_list(&user_context));
    let (rows,error)=match result {
        Ok(rows)=>(rows.iter().map(|entity| {
            let field=group["field"].as_str().unwrap();let loaded=entity.is_loaded(field);
            let value=if loaded {entity.clone().into_values().into_iter().find(|(key,_)|key==field).map(|(_,v)|v.to_json_value())} else {None};
            json!({"id":entity.id(),"version":entity.version(),"targetLoaded":loaded,"targetValue":value,
                "json":entity.borrowed_json(&mut teaql_core::EntityJsonTraversal::default())})
        }).collect::<Vec<_>>(),None),
        Err(error)=>(vec![],Some(error.to_string())),
    };
    let logs:Vec<_>=user_context.sql_logs().iter().map(|entry|json!({"sql":entry.sql,"comment":entry.comment,
        "purpose":entry.purpose,"params":entry.params.iter().map(|v|format!("{v:?}")).collect::<Vec<_>>()})).collect();
    json!({"filter":filter,"rows":rows,"error":error,"logs":logs})
}
fn main() {
    let input=include_str!(env!("TEAQL_GENERATED_SCALAR_CANDIDATE_CASES"));let corpus:Json=serde_json::from_str(input).unwrap();
    let cases:Vec<_>=corpus["cases"].as_array().unwrap().iter().map(|case| {
        let group=corpus["groups"].as_array().unwrap().iter().find(|g|g["kind"]==case["kind"]).unwrap();
        json!({"id":case["id"],"value":observe(case,group)})
    }).collect();
    println!("{}",json!({"input":input,"cases":cases}));
}
