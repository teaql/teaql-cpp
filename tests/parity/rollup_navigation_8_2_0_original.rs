use serde_json::{Value as Json,json};
use std::io::{self,BufRead};
use teaql_core::*;

fn membership(scope:&QueryRequestScope, relation:Option<&str>, nested:bool)->Expr {
    let descriptor=EntityDescriptor::new("Kind").property(PropertyDescriptor::new("id",DataType::U64).id());
    let mut query=SelectQuery::new("Kind").with_request_scope(scope.clone()).filter(Expr::eq("name","eligible"));
    if nested { query=query.and_filter(membership(scope,Some("kind"),false)); }
    match relation {
        Some(relation)=>request::rollup_navigation_membership(relation,"kind_id",descriptor,query),
        None=>Expr::in_subquery("kind_id",descriptor,query,"id"),
    }
}

fn expression(input:&Json,scope:&QueryRequestScope)->Expr {
    let args=||input["args"].as_array().unwrap().iter().map(|arg|expression(arg,scope)).collect::<Vec<_>>();
    match input["kind"].as_str().unwrap() {
        "navigation"=>membership(scope,Some(input["relation"].as_str().unwrap()),false),
        "business"=>membership(scope,None,false),
        "nested_business"=>membership(scope,None,true),
        "scalar"=>Expr::value(1_i64),
        "column"=>Expr::column("id"),
        "and"=>Expr::And(args()), "or"=>Expr::Or(args()),
        "not"=>Expr::Not(Box::new(expression(&input["args"][0],scope))),
        "is_null"=>Expr::IsNull(Box::new(expression(&input["args"][0],scope))),
        "is_not_null"=>Expr::IsNotNull(Box::new(expression(&input["args"][0],scope))),
        "function"=>Expr::function(match input["function"].as_str().unwrap() {
            "Identity"=>ExprFunction::Identity,"CountDistinct"=>ExprFunction::CountDistinct,
            "Soundex"=>ExprFunction::Soundex,_=>panic!("invalid function")},args()),
        "binary"=>Expr::binary(expression(&input["args"][0],scope),match input["op"].as_str().unwrap() {
            "Eq"=>BinaryOp::Eq,"Ne"=>BinaryOp::Ne,"Gt"=>BinaryOp::Gt,"Gte"=>BinaryOp::Gte,
            "Lt"=>BinaryOp::Lt,"Lte"=>BinaryOp::Lte,"Like"=>BinaryOp::Like,"NotLike"=>BinaryOp::NotLike,
            "In"=>BinaryOp::In,"NotIn"=>BinaryOp::NotIn,"InLarge"=>BinaryOp::InLarge,
            "NotInLarge"=>BinaryOp::NotInLarge,_=>panic!("invalid operator")},expression(&input["args"][1],scope)),
        "between"=>Expr::Between {expr:Box::new(expression(&input["args"][0],scope)),
            lower:Box::new(expression(&input["args"][1],scope)),upper:Box::new(expression(&input["args"][2],scope))},
        _=>panic!("invalid expression"),
    }
}

fn observe(input:&Json)->Json {
    let scope=QueryRequestScope::root("School",QueryIntent::new("Load schools","Render dashboard").unwrap());
    let mut query=SelectQuery::new("School").with_request_scope(scope.clone());
    if !input["tree"].is_null() {
        let mut expr=expression(&input["tree"],&scope);
        for _ in 0..input["wrap_not"].as_u64().unwrap() {expr=Expr::Not(Box::new(expr));}
        match input["position"].as_str().unwrap() {
            "filter"=>query.filter=Some(expr), "having"=>query.having=Some(expr),
            "projection"=>query.expr_projection.push(NamedExpr::new("selection",expr)),
            "order"=>query.order_by.push(OrderBy::expr(expr,SortDirection::Asc)),
            "relation"=>query=query.relation_query("kind",SelectQuery::new("Kind").filter(expr)),
            "group"=>query=query.object_group_by("kind","kind_id",SelectQuery::new("Kind").filter(expr)),
            _=>panic!("invalid position"),
        }
    }
    let count=input["graph_queries"].as_u64().unwrap();
    if count>1 {
        let mut child=SelectQuery::new("Graph");
        for _ in 2..count {child=SelectQuery::new("Graph").object_group_by("parent","parent_id",child);}
        query=query.object_group_by("graph","graph_id",child);
    }
    let before=format!("{query:?}");
    let copied=query.clone();
    let mut steps=Vec::new();
    for _ in 0..2 {
        let error=request::clear_rollup_navigation(&mut query,input["relation"].as_str().unwrap(),
            input["identity"].as_str().unwrap()).err();
        steps.push(json!({"error":error,"debug":format!("{query:?}"),"pretty":format!("{query:#?}"),
            "filter":format!("{:?}",query.filter)}));
    }
    json!({"id":input["id"],"before":before,"copy_after":format!("{copied:?}"),"steps":steps})
}

pub(super) fn main() {
    for line in io::stdin().lock().lines() {
        let input:Json=serde_json::from_str(&line.unwrap()).unwrap();
        println!("{}",observe(&input));
    }
}
