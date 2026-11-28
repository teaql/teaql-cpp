//! Original-runtime SQLite membership admission observations.
use serde_json::{Value as J,json};
use std::{io::{self,BufRead},sync::{Arc,Mutex}};
use teaql_core::{DataType as T,EntityDescriptor as D,PropertyDescriptor as P,RelationDescriptor as R,Expr,SelectQuery,OrderBy};
use teaql_runtime::{DataServiceError,EntityDataService,InMemoryMetadataStore,PurposedSelectQuery,RequestPolicy,RuntimeError,SqlLogOptions,UserContext};
use teaql_sql::{DatabaseKind,SqlDialect,quote_identifier_if_needed};
use teaql_provider_sqlite::SqliteMutationExecutor;
struct Dialect;
impl SqlDialect for Dialect {
    fn kind(&self)->DatabaseKind { DatabaseKind::Sqlite }
    fn quote_ident(&self,name:&str)->String { quote_identifier_if_needed(name,'"') }
    fn placeholder(&self,_:usize)->String { "?".into() }
}
struct Policy {mode:String,events:Arc<Mutex<Vec<(String,String)>>>}
impl RequestPolicy for Policy {
    fn enforce_select(&self,_:&UserContext,query:&mut SelectQuery)->Result<(),RuntimeError> {
        self.events.lock().unwrap().push((query.entity.clone(),query.request_scope().map(|s|s.comment()).unwrap_or("<unbound>").into()));
        if query.entity=="Kind" {
            if self.mode=="deny" {return Err(RuntimeError::Policy("AUDIT_KIND_DENIED".into()));}
            if self.mode=="restrict" {*query=query.clone().and_filter(Expr::eq("ordinal",1i32));}
            if self.mode=="rewrite" {query.entity="Platform".into();}
        }
        Ok(())
    }
}
fn observe(input:&J)->J {
    let descriptors=vec![
        D::new("School").table_name("legacy_school").property(P::new("id",T::I64).id())
            .property(P::new("capacity",T::I64).column_name("Legacy Capacity"))
            .property(P::new("kind_id",T::I64).column_name("Legacy Kind Key"))
            .relation(R::new("kind","Kind").local_key("kind_id")),
        D::new("Kind").table_name("legacy_kind").property(P::new("id",T::I64).id())
            .property(P::new("label",T::Text).column_name("Legacy Kind Label"))
            .property(P::new("ordinal",T::I64)).property(P::new("platform_id",T::I64))
            .relation(R::new("platform","Platform").local_key("platform_id")),
        D::new("Platform").table_name("legacy_platform").property(P::new("id",T::I64).id()).property(P::new("name",T::Text))];
    let store=descriptors.iter().cloned().fold(InMemoryMetadataStore::new(),|s,d|s.with_entity(d));
    let events=Arc::new(Mutex::new(Vec::new()));
    let mode=input["policy"].as_str().unwrap();
    let context=UserContext::new().with_metadata(store.clone()).with_request_policy(Policy{mode:mode.into(),events:events.clone()})
        .with_sql_log_options(SqlLogOptions::select_only());
    let connection=rusqlite::Connection::open_in_memory().unwrap();
    connection.execute_batch("CREATE TABLE legacy_school(id INTEGER PRIMARY KEY, \"Legacy Capacity\" INTEGER, \"Legacy Kind Key\" INTEGER);
        CREATE TABLE legacy_kind(id INTEGER PRIMARY KEY, \"Legacy Kind Label\" TEXT, ordinal INTEGER, platform_id INTEGER);
        CREATE TABLE legacy_platform(id INTEGER PRIMARY KEY, name TEXT);
        INSERT INTO legacy_platform VALUES(1,'Campus');
        INSERT INTO legacy_kind VALUES(1001,'shared',1,1),(1002,'shared',2,1);
        INSERT INTO legacy_school VALUES(1,800,1001),(2,800,1001),(3,800,1001),(4,800,1001),(5,100,1002);").unwrap();
    let executor=teaql_sql::SqlDataServiceExecutor::new(Dialect,SqliteMutationExecutor::from_connection(connection),store);
    let statistical=input["statistical"].as_bool().unwrap();
    let mut child=SelectQuery::new("Kind").comment("Read membership population");
    child=if statistical {child.project_expr("selected",Expr::max_expr(Expr::column("id")))} else {child.project("id").filter(Expr::eq("ordinal",2i32))};
    let membership=Expr::in_subquery("kind_id",descriptors[1].clone(),child,if statistical {"selected"} else {"id"});
    let mut query=SelectQuery::new("School").project("id").order_asc("id");
    let location=input["location"].as_str().unwrap();
    match location {
        "filter"=>query=query.filter(membership),
        "projection"=>query=query.project_expr("visible",membership),
        "order"=>{query.order_by.clear();query.order_by.push(OrderBy::asc_expr(membership));query=query.order_asc("id");},
        "having"=>{query.projection.clear();query.order_by.clear();query=query.group_by("kind_id").count("schools").having(membership);},
        _=>panic!("audit location")
    }
    query=query.comment("Audit query");
    let authorized=PurposedSelectQuery::new(query,"Verify population governance");
    let service=EntityDataService::for_executor(&context,"School",&executor);
    let outcome=futures_executor::block_on(service.fetch_all(&authorized));
    let observed=events.lock().unwrap().clone();
    let (rows,error)=match outcome {
        Ok(rows)=>(json!(rows.into_iter().map(|r|r.into_map().into_iter().map(|(k,v)|(k,v.to_json_value())).collect::<serde_json::Map<_,_>>()).collect::<Vec<_>>()),J::Null),
        Err(error)=>{eprintln!("AUDIT {location} {mode} {statistical}: {error}");
            let name=match error {DataServiceError::Runtime(_)=>"Runtime",DataServiceError::Executor(_)=>"Executor",DataServiceError::Entity(_)=>"Entity"};
            (J::Null,json!(name))}
    };
    json!({"policy_entities":observed.iter().map(|e|e.0.clone()).collect::<Vec<_>>(),"policy_comments":observed.iter().map(|e|e.1.clone()).collect::<Vec<_>>(),
        "statements":context.sql_logs().len(),"rows":rows,"error":error})
}
fn main() {for line in io::stdin().lock().lines() {let input:J=serde_json::from_str(&line.unwrap()).unwrap();println!("{}",observe(&input));}}
