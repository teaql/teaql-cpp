//! Public helper observations only; private diagnostic_source is not exposed.
use serde_json::{Value as J, json};
use std::{collections::BTreeMap, io::{self, BufRead}, sync::Mutex};
use teaql_core::{DataType, EntityDescriptor, Expr, PropertyDescriptor, QueryIntent, QueryOperation,
    QueryOperationKind as K, QueryRequestScope, RelationDescriptor, SelectQuery, SmartList, CompactRow, Value};
use teaql_core::request::{self, QueryOptions, QuerySelection};
use teaql_runtime::{InMemoryMetadataStore, PurposedSelectQuery, RuntimeError, TeaqlRuntime, UserContext};

fn option<'a>(input: &'a J, key: &str, fallback: &'a str) -> &'a str { input.get(key).and_then(J::as_str).unwrap_or(fallback) }
fn flag(input: &J, key: &str, fallback: bool) -> bool { input.get(key).and_then(J::as_bool).unwrap_or(fallback) }
fn operation(source: Option<&QueryOperation>) -> J {
    source.map(|s|json!({"kind":format!("{:?}",s.kind()),"method":s.method(),"alias":s.alias(),"relation":s.relation(),"comment":s.comment()})).unwrap_or(J::Null)
}
fn scope(source: Option<&QueryRequestScope>) -> J {
    let Some(mut current)=source else { return J::Null; };
    let mut result=Vec::new();
    loop {
        result.push(json!({"name":current.request_name(),"comment":current.comment(),"purpose":current.purpose(),"operation":operation(current.operation())}));
        match current.parent_request() { Some(parent)=>current=parent, None=>break }
    }
    json!(result)
}
fn expression(source: &Expr, level: usize) -> J {
    if level>64 { panic!("observer expression fixture bound"); }
    let (kind,args)=match source {
        Expr::Column(name)=>return json!({"kind":"Column","name":name,"args":[]}),
        Expr::Value(value)=>return json!({"kind":"Value","value":value.to_json_value(),"args":[]}),
        Expr::LikePattern{..}=>panic!("unused fixture shape"),
        Expr::Function{function,args}=>return json!({"kind":"Function","function":format!("{function:?}"),"args":args.iter().map(|a|expression(a,level+1)).collect::<Vec<_>>()}),
        Expr::Binary{left,op,right}=>return json!({"kind":"Binary","op":format!("{op:?}"),"args":[expression(left,level+1),expression(right,level+1)]}),
        Expr::SubQuery{left,op,query,entity}=>{
            let mut result=json!({"kind":"SubQuery","op":format!("{op:?}"),"args":[expression(left,level+1)]});
            result["entity"]=json!(entity.name); result["query"]=shape(query,level+1); return result;
        },
        Expr::Between{expr,lower,upper}=>("Between",vec![expr.as_ref(),lower.as_ref(),upper.as_ref()]),
        Expr::IsNull(expr)=>("IsNull",vec![expr.as_ref()]), Expr::IsNotNull(expr)=>("IsNotNull",vec![expr.as_ref()]),
        Expr::Not(expr)=>("Not",vec![expr.as_ref()]), Expr::And(args)=>("And",args.iter().collect()), Expr::Or(args)=>("Or",args.iter().collect()),
    };
    json!({"kind":kind,"args":args.into_iter().map(|a|expression(a,level+1)).collect::<Vec<_>>()})
}
fn shape(source: &SelectQuery, level: usize) -> J {
    if level>64 { panic!("observer query fixture bound"); }
    json!({"entity":source.entity,"comment":source.comment,"purpose":source.purpose,"scope":scope(source.request_scope()),
        "projection":source.projection,"groups":source.group_by,"partition":source.partition_by,
        "filter":source.filter.as_ref().map(|e|expression(e,level+1)),"having":source.having.as_ref().map(|e|expression(e,level+1)),
        "aggregates":source.aggregates.iter().map(|a|json!({"function":format!("{:?}",a.function),"field":a.field,"alias":a.alias})).collect::<Vec<_>>(),
        "orders":source.order_by.iter().map(|o|json!({"field":o.field,"direction":format!("{:?}",o.direction),"expr":o.expr.as_ref().map(|e|expression(e,level+1))})).collect::<Vec<_>>(),
        "expressions":source.expr_projection.iter().map(|e|json!({"alias":e.alias,"expr":expression(&e.expr,level+1)})).collect::<Vec<_>>(),
        "relations":source.relations.iter().map(|r|json!({"name":r.name,"operation":operation(r.operation.as_ref()),"query":r.query.as_ref().map(|q|shape(q,level+1))})).collect::<Vec<_>>(),
        "object_groups":source.object_group_bys.iter().map(|g|json!({"name":g.property_name,"storage":g.storage_field,"operation":operation(g.operation.as_ref()),"query":shape(&g.query,level+1)})).collect::<Vec<_>>(),
        "relation_aggregates":source.relation_aggregates.iter().map(|a|json!({"relation":a.relation_name,"alias":a.alias,"single":a.single_result,"operation":operation(a.operation.as_ref()),"query":shape(&a.query,level+1)})).collect::<Vec<_>>(),
        "traces":source.trace_chain.iter().map(|n|json!({"kind":format!("{:?}",n.kind),"name":n.entity_type,"comment":n.comment})).collect::<Vec<_>>(),
        "slice":source.slice.map(|s|json!({"offset":s.offset,"limit":s.limit})),
        "facets":source.facets.len(),"enhancements":source.child_enhancements.len()})
}
fn native(kind:K,input:&J,fallback:&str)->QueryOperation {
    let mut result=if flag(input,"native",true) {QueryOperation::new(kind,option(input,"method",fallback))} else {QueryOperation::framework(kind)};
    if let Some(alias)=input.get("operation_alias").and_then(J::as_str) { result=result.with_alias(alias); }
    result
}
fn selection(entity:&str,input:&J)->QuerySelection {
    let mut source=SelectQuery::new(entity).project("id");
    if let Some(local)=input.get("local_comment").and_then(J::as_str) { source=source.comment(local); }
    if flag(input,"child_bound",false) {
        if let Ok(intent)=QueryIntent::new(option(input,"local_comment","Captured template"),"Another invocation") {
            source=source.with_request_scope(QueryRequestScope::root(entity,intent));
        }
    }
    let mut result=QuerySelection::new(source);
    result.query_options.comment=input.get("selection_comment").and_then(J::as_str).map(str::to_owned);
    result
}
fn add_facets(selected:&mut QuerySelection,input:&J,nested:u64) {
    let mut child=selection(if selected.query.entity=="Parent" {"Child"} else {"Parent"},input);
    if nested>0 { add_facets(&mut child,input,nested-1); }
    let name=option(input,"alias","items");
    let relation=if flag(input,"missing_relation",false) {"unknown"} else if selected.query.entity=="Parent" {"child"} else {"parents"};
    let mut facet=request::FacetRequest::new(name,relation,child,flag(input,"include_all",true));
    if flag(input,"native",true) { facet=facet.with_operation(native(K::Facet,input,"facetBy").with_alias(name).with_relation(relation)); }
    selected.query_options.facets.push(facet);
}
struct Adapter { context:UserContext, calls:Mutex<Vec<J>>, failure:bool }
impl TeaqlRuntime for Adapter {
    fn user_context(&self)->&UserContext { &self.context }
    async fn fetch_facet_smart_list(&self, entity:&str, query:&PurposedSelectQuery, aggregates:&[teaql_core::RelationAggregate],prefix:Vec<teaql_core::TraceNode>)->Result<SmartList<CompactRow>,RuntimeError> {
        let mut captured=query.as_query().clone(); captured.relation_aggregates=aggregates.to_vec();
        let index={ let mut calls=self.calls.lock().unwrap(); calls.push(json!({"entity":entity,"query":shape(&captured,0),"prefix":prefix.len()})); calls.len() as u64 };
        if self.failure { return Err(RuntimeError::Policy("FACET_ADAPTER_DENIED".into())); }
        let mut rows=SmartList::new(vec![CompactRow::from_map(BTreeMap::from([("id".into(),Value::U64(index))]))]);
        rows.total_count=Some(index); Ok(rows)
    }
}
fn facet_results(facets:&BTreeMap<String,SmartList<CompactRow>>)->J {
    json!(facets.iter().map(|(name,rows)|(name.clone(),json!({"rows":rows.data.len(),"total":rows.total_count,"facets":facet_results(&rows.facets)}))).collect::<BTreeMap<_,_>>())
}
fn observe(input:&J)->J {
    let comment=option(input,"comment","Load matching parents");
    let purpose=option(input,"purpose","Render bounded results");
    let intent=match QueryIntent::new(comment,purpose) {Ok(i)=>i,Err(e)=>return json!({"error":e.code()})};
    let mut source=SelectQuery::new(if flag(input,"missing_entity",false) {"Missing"} else {"Parent"})
        .comment(comment).projects(["id","name"]).order_asc("id").page(2,3).filter(Expr::eq("status","ACTIVE"));
    let alias=option(input,"alias","count");
    if flag(input,"count",true) { source=if flag(input,"field_count",false) {source.count_field("name",alias)} else {source.count(alias)}; }
    if flag(input,"other_aggregate",false) { source=source.sum("amount","sum"); }
    if flag(input,"group",false) { source=source.group_by("status"); }
    if flag(input,"having",false) { source=source.having(Expr::gt("count",1i32)); }
    if flag(input,"partition",false) { source=source.partition_by("status"); }
    if flag(input,"expression",false) { source=source.project_expr("literal",Expr::value(7i32)); }
    let child=selection("Child",input);
    if flag(input,"relations",false) { source=source.relation_query("child",child.query.clone()); }
    if flag(input,"object_group",false) { source=source.object_group_by("child","child_id",child.query.clone()); }
    if flag(input,"enhancements",false) { source.child_enhancements.push(child.query.clone()); }
    let mut options=QueryOptions::default();
    let operation=native(K::NamedCount,input,"countAs").with_alias(option(input,"marker_alias",alias));
    if flag(input,"marker",true) { options.page_count_operation=Some(operation.clone()); }
    if flag(input,"root_bound",false) { source=source.clone().with_request_scope(QueryRequestScope::root(&source.entity,intent)); }
    let action=option(input,"action","count");
    if action=="adapters" {
        let mut selected=QuerySelection::new(source);
        selected.relation_selections.push(request::RelationSelection::new("child",child.clone()).with_operation(native(K::RelationSelect,input,"selectChild")));
        selected.query_options.relation_aggregates.push(request::RelationAggregate::new("child",alias,child.clone(),true).with_operation(native(K::Aggregate,input,"statsFromChild")));
        selected.query_options.object_group_bys.push(request::ObjectGroupBy::new("child","child_id",child).with_operation(native(K::Aggregate,input,"groupByChild")));
        add_facets(&mut selected,input,input.get("nested").and_then(J::as_u64).unwrap_or(0));
        return json!({"query":shape(&selected.into_query(),0)});
    }
    let mut authorized=PurposedSelectQuery::new(source.clone(),purpose);
    let before=shape(authorized.as_query(),0);
    if action=="facets" {
        let parent=EntityDescriptor::new("Parent").property(PropertyDescriptor::new("id",DataType::U64).id()).relation(RelationDescriptor::new("child","Child").local_key("child_id"));
        let target=EntityDescriptor::new("Child").property(PropertyDescriptor::new("id",DataType::U64).id()).relation(RelationDescriptor::new("parents","Parent").local_key("id").foreign_key("child_id").many());
        let adapter=Adapter {context:UserContext::new().with_metadata(InMemoryMetadataStore::new().with_entity(parent).with_entity(target)),calls:Mutex::new(Vec::new()),failure:flag(input,"failure",false)};
        let mut selected=QuerySelection::new(authorized.as_query().clone());
        add_facets(&mut selected,input,input.get("nested").and_then(J::as_u64).unwrap_or(0));
        let output=futures_executor::block_on(teaql_runtime::execute_facets(&adapter,authorized.as_query(),&selected.query_options));
        let mut result=json!({"calls":*adapter.calls.lock().unwrap(),"source_unchanged":before==shape(authorized.as_query(),0)});
        match output { Ok(facets)=>result["facets"]=facet_results(&facets),Err(error)=>result["error"]=json!(match error {
            RuntimeError::MissingEntity(_)=>"MissingEntity",RuntimeError::MissingRelation{..}=>"MissingRelation",RuntimeError::RequestIntent(_)=>"RequestIntent",RuntimeError::Policy(_)=>"Policy",_=>"Graph"}) }
        return result;
    }
    let mut result=if action=="exact" {
        authorized=authorized.for_exact_count_with_operation(alias,operation);
        json!({"query":shape(authorized.as_query(),0)})
    } else {
        let counted=authorized.take_requested_list_count(&options);
        json!({"query":shape(authorized.as_query(),0),"count":counted.as_ref().map(|c|shape(c.1.as_query(),0)),"alias":counted.map(|c|c.0)})
    };
    result["template"]=shape(&source,0); result
}
fn main() {
    for line in io::stdin().lock().lines() {
        let input: J=serde_json::from_str(&line.unwrap()).unwrap();
        println!("{}",observe(&input));
    }
}
