//! Shared SQL compiler observations, with real primitive SQLite execution.
use serde_json::{Value as J, json};
use std::{collections::BTreeMap, io::{self, BufRead}};
use teaql_core::{Aggregate, AggregateFunction as A, DataType as T, EntityDescriptor as D,
    Expr, NamedExpr, PropertyDescriptor as P, RelationDescriptor as R, SelectQuery};
use teaql_core::aggregation_plan::StatisticalPlan;
use teaql_sql::{DatabaseKind, SqlDialect, quote_identifier_if_needed};
use teaql_provider_sqlite::SqliteMutationExecutor;

struct Dialect;
impl SqlDialect for Dialect {
    fn kind(&self) -> DatabaseKind { DatabaseKind::Sqlite }
    fn quote_ident(&self, name: &str) -> String { quote_identifier_if_needed(name, '"') }
    fn placeholder(&self, _: usize) -> String { "?".into() }
}
fn flag(input: &J, key: &str) -> bool { input.get(key).and_then(J::as_bool).unwrap_or(false) }
fn option<'a>(input: &'a J, key: &str, default: &'a str) -> &'a str { input.get(key).and_then(J::as_str).unwrap_or(default) }
fn number(input: &J, key: &str) -> Option<i64> { input.get(key).and_then(J::as_i64) }
fn source(parent: SelectQuery) -> SelectQuery {
    SelectQuery::new("School").group_by("kind_id").count("schools").avg("capacity", "mean").sum("capacity", "total")
        .object_group_by("kind", "kind_id", parent)
}
fn extra_function(name: &str) -> A {
    match name { "CountDistinct"=>A::CountDistinct, "Stddev"=>A::Stddev, "StddevPop"=>A::StddevPop,
        "VarSamp"=>A::VarSamp, "VarPop"=>A::VarPop, "BitAnd"=>A::BitAnd, "BitOr"=>A::BitOr, "BitXor"=>A::BitXor, _=>panic!("extra function") }
}
fn observe(input: &J) -> J {
    let mut descriptors = vec![
        D::new("School").table_name("legacy_school").property(P::new("id",T::I64).id())
            .property(P::new("capacity",T::I64).column_name("Legacy Capacity"))
            .property(P::new("kind_id",T::I64).column_name("Legacy Kind Key"))
            .relation(R::new("kind","Kind").local_key("kind_id")),
        D::new("Kind").table_name("legacy_kind").property(P::new("id",T::I64).id())
            .property(P::new("label",T::Text).column_name("Legacy Kind Label"))
            .property(P::new("ordinal",T::I64)).property(P::new("platform_id",T::I64))
            .relation(R::new("platform","Platform").local_key("platform_id")),
        D::new("Platform").table_name("legacy_platform").property(P::new("id",T::I64).id()).property(P::new("name",T::Text))];
    if flag(input,"mask_source") { descriptors[0] = descriptors[0].clone().audit_mask_fields(vec!["capacity".into()]); }
    if flag(input,"mask_parent") { descriptors[1] = descriptors[1].clone().audit_mask_fields(vec!["ordinal".into()]); }
    let connection = rusqlite::Connection::open_in_memory().unwrap();
    connection.execute_batch("CREATE TABLE legacy_school(id INTEGER PRIMARY KEY, \"Legacy Capacity\" INTEGER, \"Legacy Kind Key\" INTEGER);
        CREATE TABLE legacy_kind(id INTEGER PRIMARY KEY, \"Legacy Kind Label\" TEXT, ordinal INTEGER, platform_id INTEGER);
        CREATE TABLE legacy_platform(id INTEGER PRIMARY KEY, name TEXT);
        INSERT INTO legacy_platform VALUES(1,'Campus');
        INSERT INTO legacy_kind VALUES(1001,'shared',1,1),(1002,'shared',2,1);
        INSERT INTO legacy_school VALUES(1,800,1001),(2,800,1001),(3,800,1001),(4,800,1001),(5,100,1002);").unwrap();
    if flag(input,"extra") { connection.execute_batch("INSERT INTO legacy_kind VALUES(1003,'other',4,1); INSERT INTO legacy_school VALUES(6,999,1003)").unwrap(); }
    if flag(input,"null_label") { connection.execute_batch("UPDATE legacy_kind SET \"Legacy Kind Label\"=NULL").unwrap(); }
    let executor = SqliteMutationExecutor::from_connection(connection);
    let mode = option(input,"mode","layered");
    let mut parent = SelectQuery::new("Kind").count("types").sum("ordinal","ranks");
    if mode=="multihop" {
        parent = parent.group_by("platform_id").object_group_by("platform","platform_id",SelectQuery::new("Platform").group_by("name").count("platforms"));
    } else if mode!="global" { parent = parent.group_by("label"); }
    if let Some(n)=number(input,"parent_gt") { parent=parent.filter(Expr::gt("ordinal",n)); }
    if let Some(n)=number(input,"parent_having") { parent=parent.having(Expr::gt("types",n)); }
    if input.get("parent_order").is_some() { parent=parent.order_desc(option(input,"parent_order","")); }
    if let Some(n)=number(input,"parent_limit") { parent=parent.limit(n as u64); }
    if let Some(n)=number(input,"literal_parent") { parent=parent.aggregate_expression(NamedExpr::new("literal",Expr::sum_expr(Expr::value(n)))); }
    let mut query=if mode=="ordinary" { parent.clone() } else { source(parent) };
    if mode=="global" { query.group_by.clear(); }
    if let Some(n)=number(input,"source_gt") { query=query.filter(Expr::gt("capacity",n)); }
    if let Some(n)=number(input,"root_having") { query=query.having(Expr::gt("schools",n)); }
    if input.get("root_order").is_some() { query=query.order_desc(option(input,"root_order","")); }
    if let Some(n)=number(input,"root_limit") { query=query.limit(n as u64); }
    if let Some(n)=number(input,"root_offset") { query=query.offset(n as u64); }
    if let Some(n)=number(input,"literal_root") { query=query.aggregate_expression(NamedExpr::new("literal",Expr::sum_expr(Expr::value(n)))); }
    if flag(input,"bad_order") { query=query.order_asc("capacity"); }
    if flag(input,"gbk") { query=query.order_gbk_asc(if mode=="ordinary" {"label"} else {"kind.label"}); }
    if flag(input,"ambiguous") { query=query.sum("capacity","duplicate").order_expr_asc(Expr::sum_expr(Expr::column("capacity"))); }
    if flag(input,"named_dimension") { query=query.group_by("capacity").project_expr("bucket",Expr::column("capacity")); }
    match option(input,"shape","") {
        "partition"=>query=query.partition_by("id"), "raw"=>query=query.raw_sql("SELECT 1"),
        "projection"=>query=query.project_raw("raw","1"), _=>() }
    if input.get("extra_function").is_some() { query=query.aggregate(Aggregate::new(extra_function(option(input,"extra_function","")),"capacity","extra")); }
    if let Some(n)=number(input,"nested") {
        let target=SelectQuery::new("Kind").group_by("id");
        let child=source(target).having(Expr::gt("schools",n));
        let mut descriptor=descriptors[0].clone();
        if flag(input,"tampered") { descriptor.properties[1].column_name="tampered".into(); }
        let predicate=if flag(input,"negative") { Expr::not_in_subquery("kind_id",descriptor,child,"kind.id") }
                      else { Expr::in_subquery("kind_id",descriptor,child,"kind.id") };
        query=query.and_filter(predicate);
    }
    let before=query.clone();
    let plan=if mode=="empty"||mode=="ordinary" {StatisticalPlan{layers:vec![],dimensions:vec![],measures:vec![]}}
             else {StatisticalPlan::build(&query,|name|descriptors.iter().find(|d|d.name==name)).unwrap()};
    let compiled=if mode=="ordinary" {Dialect.compile_select(&descriptors[1],&query)}
                 else {teaql_sql::compile_statistical_plan(&Dialect,&plan)};
    let compiled=match compiled {Ok(c)=>c,Err(e)=>return json!({"error":e.to_string()})};
    let mut output=json!({"sql":compiled.sql,"unchanged":query==before,
        "params":compiled.params.iter().map(|v|format!("{v:?}")).collect::<Vec<_>>(),
        "policies":compiled.log_context.parameter_policies.iter().map(|p|format!("{p:?}")).collect::<Vec<_>>()});
    if input.get("execute").and_then(J::as_bool).unwrap_or(true) {
        let mut rows=executor.fetch_all_compact(&compiled).unwrap();
        if mode!="ordinary" { rows=teaql_sql::decode_statistical_rows(&plan,rows).unwrap(); }
        output["rows"]=json!(rows.into_iter().map(|row|row.into_map().into_iter().map(|(k,v)|(k,format!("{v:?}"))).collect::<BTreeMap<_,_>>()).collect::<Vec<_>>());
    }
    output
}
fn main() {
    for line in io::stdin().lock().lines() {
        let input:J=serde_json::from_str(&line.unwrap()).unwrap();
        println!("{}",observe(&input));
    }
}
