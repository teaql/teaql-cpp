extern crate teaql_runtime;
use domain::{E, Person, Q, Document};
use teaql_core::eval_location::NotLoadedDiagnostic;
use serde_json::{Value as Json, json};
use std::{
    collections::BTreeMap,
    future::Future,
    sync::Arc,
    task::{Context, Poll, Wake, Waker},
};
use teaql_core::{CompactRow, Entity, TeaqlEntity, Value};
use teaql_runtime::{EntityRuntimeState, JsonFieldNamingProfile, LedgerEntity, RuntimeError};

struct NoWake;
impl Wake for NoWake {
    fn wake(self: Arc<Self>) {}
}
fn wait<T>(future: impl Future<Output = T>) -> T {
    let mut future = Box::pin(future);
    let waker = Waker::from(Arc::new(NoWake));
    let mut context = Context::from_waker(&waker);
    loop {
        if let Poll::Ready(value) = future.as_mut().poll(&mut context) {
            return value;
        }
    }
}
fn expression<T>(value: Result<Option<T>, NotLoadedDiagnostic>, encode:impl FnOnce(T)->Json) -> Json {
    match value {
        Ok(Some(value)) => json!({"state":"Value","value":encode(value)}),
        Ok(None) => json!({"state":"Null"}),
        Err(error) => json!({"state":"NotLoaded","wire":error.to_wire(),"human":error.to_string()}),
    }
}
macro_rules! view {
    ($entity:expr,$entry:ident)=>{{
        let entity=$entity;
        json!({"id":entity.status_id(), "idExpression":expression(E::$entry(entity).get_status_id().try_eval(),|v|json!(v)), "loaded":entity.is_loaded("status_id"),
            "flags":[entity.status_is_draft(),entity.status_is_in_progress(),entity.status_is_done()],
            "expressions":[expression(E::$entry(entity).status_is_draft().try_eval(),|v|json!(v)),
                expression(E::$entry(entity).status_is_in_progress().try_eval(),|v|json!(v)),
                expression(E::$entry(entity).status_is_done().try_eval(),|v|json!(v))],
            "changed":entity.changed_status_id().map(|value|value.to_json_value())})
    }};
}
fn model(input: &Json) -> Json {
    macro_rules! run {
        ($model:ty,$entry:ident)=>{{
            let mut row=BTreeMap::from([("id".into(),Value::U64(7)),("version".into(),Value::I64(3)),
                ("name".into(),Value::Text("original".into())),("tenant_id".into(),Value::U64(1)),
                ("phase".into(),Value::Text("Draft".into()))]);
            row.insert("active".into(),Value::Bool(true));
            if input["model"]=="document" {row.insert("quantity".into(),Value::I64(7));}
            if input["loaded"]==true {row.insert("status_id".into(),input["id"].as_u64().map(Value::U64).unwrap_or(Value::Null));}
            let mut entity=<$model>::from_compact_row(CompactRow::from_map(row)).unwrap();
            entity.attach_runtime_state_recursive(EntityRuntimeState::default());
            let copy=entity.clone(); let before=view!(&entity,$entry);
            for _ in 0..if input["repeat"]==true {2} else {1} {
                match input["candidate"].as_str().unwrap() {
                    "draft"=>{entity.update_status_to_draft();},
                    "in_progress"=>{entity.update_status_to_in_progress();},
                    "done"=>{entity.update_status_to_done();}, _=>{},
                }
            }
            json!({"before":before,"after":view!(&entity,$entry),"copy":view!(&copy,$entry)})
        }};
    }
    if input["model"] == "person" {
        run!(Person, person)
    } else {
        run!(Document, document)
    }
}
macro_rules! candidate_filter {
    ($request:expr,$input:expr; $s1:ident,$n1:ident,$s2:ident,$n2:ident,$s3:ident,$n3:ident;
         $p1:ident,$q1:ident,$p2:ident,$q2:ident,$p3:ident,$q3:ident; $u:ident,$k:ident) => {{
        let input = $input;
        let request = $request;
        match (
            input["field"].as_str().unwrap(),
            input["candidate"].as_str().unwrap(),
            input["negative"] == true,
        ) {
            ("status_nullability", "unknown", _) => request.$u(),
            ("status_nullability", "known", _) => request.$k(),
            ("status", "draft", false) => request.$s1(),
            ("status", "draft", true) => request.$n1(),
            ("status", "in_progress", false) => request.$s2(),
            ("status", "in_progress", true) => request.$n2(),
            ("status", "done", false) => request.$s3(),
            ("status", "done", true) => request.$n3(),
            ("phase", "draft", false) => request.$p1(),
            ("phase", "draft", true) => request.$q1(),
            ("phase", "in_progress", false) => request.$p2(),
            ("phase", "in_progress", true) => request.$q2(),
            ("phase", "done", false) => request.$p3(),
            ("phase", "done", true) => request.$q3(),
            _ => unreachable!(),
        }
    }};
}
macro_rules! record_filter {
    ($request:expr,$input:expr)=>{{
        if $input["field"]=="tag" {
            match($input["candidate"].as_str().unwrap(),$input["negative"]==true) {
                ("red",false)=>$request.with_tag_is_red(),("red",true)=>$request.with_tag_is_not_red(),
                ("blue",false)=>$request.with_tag_is_blue(),("blue",true)=>$request.with_tag_is_not_blue(),
                ("null",false)=>$request.with_tag_is_null(),("null",true)=>$request.with_tag_is_not_null(),_=>unreachable!(),
            }
        } else if $input["field"] == "tag_nullability" {
            if $input["candidate"] == "unknown" { $request.with_tag_is_unknown() } else { $request.with_tag_is_known() }
        } else {
            candidate_filter!($request,$input;
                with_status_is_draft,with_status_is_not_draft,with_status_is_in_progress,with_status_is_not_in_progress,with_status_is_done,with_status_is_not_done;
                with_phase_is_draft,with_phase_is_not_draft,with_phase_is_in_progress,with_phase_is_not_in_progress,with_phase_is_done,with_phase_is_not_done; have_no_status,have_status)
        }
    }};
}
macro_rules! person_filter {
    ($request:expr,$input:expr)=>{
        candidate_filter!($request,$input;
            whose_status_is_draft,whose_status_is_not_draft,whose_status_is_in_progress,whose_status_is_not_in_progress,whose_status_is_done,whose_status_is_not_done;
            whose_phase_is_draft,whose_phase_is_not_draft,whose_phase_is_in_progress,whose_phase_is_not_in_progress,whose_phase_is_done,whose_phase_is_not_done; have_no_status,have_status)
    };
}
fn query(input: &Json) -> Json {
    macro_rules! run {
        ($request:expr,$apply:ident)=>{{
            let mut request=$request;
            for _ in 0..if input["repeat"]==true {2} else {1} {request=$apply!(request,input);}
            let query=request.into_query();
            json!({"filter":query.filter.map(|value|format!("{value:?}")), "projection":query.projection})
        }};
    }
    if input["model"] == "person" {
        run!(
            if input["entry"] == "minimal" {
                Q::people_minimal()
            } else {
                Q::people()
            },
            person_filter
        )
    } else {
        run!(
            if input["entry"] == "minimal" {
                Q::documents_minimal()
            } else {
                Q::documents()
            },
            record_filter
        )
    }
}
fn rows(executor: &domain::DataServiceMutationExecutor) -> Json {
    let connection = executor.connection();
    let connection = connection.lock().unwrap();
    let mut result = serde_json::Map::new();
    for (name,table,order) in [("tenant","tenant_data","id"),("status","order_status_data","id"),
        ("document","document_data","id"),("person","person_data","id"),("entry","entry_data","id")] {
        let present: bool = connection.query_row(
            "SELECT EXISTS(SELECT 1 FROM sqlite_master WHERE type='table' AND name=?)",
            [table], |row| row.get(0)).unwrap();
        let mut values = Vec::new();
        if present {
            let mut statement = connection.prepare(&format!("SELECT * FROM {table} ORDER BY {order}")).unwrap();
            let columns: Vec<_> = statement.column_names().into_iter().map(str::to_owned).collect();
            let mut cursor = statement.query([]).unwrap();
            while let Some(row) = cursor.next().unwrap() {
                let mut value = serde_json::Map::new();
                for (index, column) in columns.iter().enumerate() {
                    let cell = if matches!(column.as_str(),
                        "id" | "tenant" | "document" | "version" | "quantity" | "status" | "active") {
                        json!(row.get::<_,Option<i64>>(index).unwrap())
                    } else {
                        json!(row.get::<_,Option<String>>(index).unwrap())
                    };
                    value.insert(column.clone(), cell);
                }
                values.push(Json::Object(value));
            }
        }
        result.insert(name.into(), json!({"present":present,"rows":values}));
    }
    result.insert("autocommit".into(), json!(connection.is_autocommit()));
    Json::Object(result)
}


fn sqlite(input: &Json) -> Json {
    let user_context = wait(domain::service_runtime(domain::ServiceRuntimeConfig {database_url:":memory:".into()})).unwrap();
    let executor=user_context.require_resource::<domain::DataServiceMutationExecutor>().unwrap().clone();
    let pool=executor.connection();
    wait(user_context.ensure_schema()).unwrap();
    pool.lock().unwrap().execute_batch("INSERT INTO order_status_data(id,name,code,tenant,version) VALUES(999,'Unknown fixture','OTHER',1,1);
        INSERT INTO document_data(id,name,phase,tag,tenant,status,version,quantity,active) VALUES(7,'draft','Draft','red',1,NULL,3,7,1),(8,'next','InProgress','blue',1,22,4,7,1),(9,'done','done',NULL,1,2104194,5,7,1),(10,'unknown','other',NULL,1,999,6,7,1),(11,'literal','other','null',1,11,7,7,1);
        INSERT INTO person_data(id,name,phase,tenant,status,version,active) VALUES(7,'draft','Draft',1,NULL,3,1),(8,'next','InProgress',1,22,4,1),(9,'done','done',1,2104194,5,1),(10,'unknown','other',1,999,6,1),(11,'draft known','Draft',1,11,7,1);").unwrap();
    if input["op"] == "save" {
        macro_rules! save {
            ($request:expr,$model:ty,$id:ident)=>{{
                let mut entity=wait($request.$id(7_u64).comment("Read candidate mutation target").purpose("Prepare candidate update").execute_for_one(&user_context)).unwrap().unwrap();
                let root=entity.entity_runtime_state().unwrap();let key=entity.entity_key();
                match input["candidate"].as_str().unwrap() {"draft"=>{entity.update_status_to_draft();},"in_progress"=>{entity.update_status_to_in_progress();},"done"=>{entity.update_status_to_done();},"none"=>{},_=>panic!("Unknown candidate"),}
                let descriptor=<$model>::entity_descriptor(); let table=&descriptor.table_name;
                if input["fault"]=="conflict" {pool.lock().unwrap().execute(&format!("UPDATE {table} SET version=version+1 WHERE id=7"),[]).unwrap();}
                if input["fault"]=="trigger" {pool.lock().unwrap().execute_batch(&format!("CREATE TRIGGER fixture_failure BEFORE UPDATE ON {table} BEGIN SELECT RAISE(ABORT,'candidate write failed'); END;")).unwrap();}
                let database=|| rows(&executor);
                let before=database();let mut saved=None;let mut error=None;let mut diagnostics=Vec::new();
                match wait(teaql_runtime::save_audited_ledger_entity(entity.audit_as("Set known model candidate"),&user_context)) {
                    Ok(entity)=>saved=Some(json!(entity.into_values().into_iter().filter(|(name,_)|!name.starts_with('_')).map(|(name,value)|(name,value.to_json_value())).collect::<serde_json::Map<_,_>>())),
                    Err(value)=>{error=Some(value.to_string());if let RuntimeError::Check(values)=value {diagnostics=values.iter().map(|v|v.to_wire(JsonFieldNamingProfile::SnakeCase)).collect();}},
                }
                return json!({"saved":saved,"error":error,"diagnostics":diagnostics,"before":before,"after":database(),"pending":root.get(&key,"status_id").is_some()});
            }};
        }
        if input["model"] == "person" {
            save!(
                if input["entry"] == "minimal" {
                    Q::people_minimal()
                } else {
                    Q::people()
                },
                Person,
                whose_id_is
            )
        } else {
            save!(
                if input["entry"] == "minimal" {
                    Q::documents_minimal()
                } else {
                    Q::documents()
                },
                Document,
                with_id_is
            )
        }
    }
    macro_rules! run {
        ($request:expr,$apply:ident)=>{{
            let request=$apply!($request,input);
            let result=wait(request.order_by_id_asc().comment("Candidate equality and inequality").purpose("Read candidate rows").execute_for_list(&user_context));
            match result {Ok(rows)=>json!({"ids":rows.data.iter().map(|entity|entity.id()).collect::<Vec<_>>(),"error":null}),Err(error)=>json!({"ids":[],"error":error.to_string()})}
        }};
    }
    if input["model"] == "person" {
        run!(
            if input["entry"] == "minimal" {
                Q::people_minimal()
            } else {
                Q::people()
            },
            person_filter
        )
    } else {
        run!(
            if input["entry"] == "minimal" {
                Q::documents_minimal()
            } else {
                Q::documents()
            },
            record_filter
        )
    }
}

fn observe(input:&Json)->Json {
    match input["op"].as_str().unwrap() {
        "model"=>model(input),"query"=>query(input),_=>sqlite(input),
    }
}
fn main() {
    let input=include_str!(env!("TEAQL_GENERATED_NULLABLE_CANDIDATE_CASES"));
    let corpus:Json=serde_json::from_str(input).unwrap();
    let cases:Vec<_>=corpus["cases"].as_array().unwrap().iter().map(|case|
        json!({"id":case["id"],"value":observe(&case["input"])})).collect();
    println!("{}",json!({"input":input,"cases":cases}));
}
