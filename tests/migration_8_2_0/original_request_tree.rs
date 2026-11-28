use std::io::{self, BufRead};
use serde_json::{Value as J, json};
use teaql_core::{QueryOperation as O, QueryOperationKind as K, QueryRequestScope as S, QueryRequestTraceNode as N, QueryIntent, SelectQuery};

fn option<'a>(input: &'a J, name: &str, fallback: &'a str) -> &'a str {
    input.get(name).and_then(J::as_str).unwrap_or(fallback)
}
fn observe(input: &J) -> J {
    let intent=match QueryIntent::new(option(input,"comment","Load schools"),option(input,"purpose","Render the dashboard")) {
        Ok(intent)=>intent, Err(error)=>return json!({"error":error.code()}) };
    let kind=match option(input,"kind","Aggregate") {
        "NamedCount"=>K::NamedCount,"Facet"=>K::Facet,"RelationCount"=>K::RelationCount,
        "RelationSelect"=>K::RelationSelect,"Aggregate"=>K::Aggregate,"Pagination"=>K::Pagination,_=>panic!("kind") };
    let operation=std::panic::catch_unwind(|| match input.get("method").and_then(J::as_str) {
        Some(method)=>O::new(kind,method),None=>O::framework(kind) });
    let mut operation=match operation {Ok(operation)=>operation,Err(_)=>return json!({"error":"QUERY_OPERATION_INVALID"})};
    if let Some(alias)=input.get("alias").and_then(J::as_str) {operation=operation.with_alias(alias);}
    if let Some(relation)=input.get("relation").and_then(J::as_str) {operation=operation.with_relation(relation);}
    let root=S::root("School",intent.clone());
    let mut leaf=root.clone();
    let mut scopes=Vec::new();
    let child=|parent:&S|parent.derive_child("Kind",input.get("local_comment").and_then(J::as_str));
    match option(input,"shape","siblings") {
        "none"=>{}, "one"=>scopes.push(root.clone()),"repeated"=>{scopes.push(root.clone());scopes.push(root.clone());},
        "separate_roots"=>{scopes.push(root.clone());leaf=S::root("School",intent);scopes.push(leaf.clone());},
        "nested"=>{
            for _ in 0..input.get("depth").and_then(J::as_u64).unwrap_or(2) {
                let parent=leaf.derive_operation("Kind",operation.clone());
                leaf=match child(&parent) {Ok(value)=>value,Err(error)=>return json!({"error":error.code()})};
            }
            scopes.push(leaf.clone());scopes.push(root.clone());
        },
        shape=>{
            let left_operation=root.derive_operation("Kind",operation.clone());
            let right_operation=if shape=="operations" {root.derive_operation("Kind",operation.clone())} else {left_operation.clone()};
            let left=match child(&left_operation) {Ok(value)=>value,Err(error)=>return json!({"error":error.code()})};
            let right=match child(&right_operation) {Ok(value)=>value,Err(error)=>return json!({"error":error.code()})};
            scopes.push(left.clone());scopes.push(right.clone());scopes.push(root.clone());scopes.push(left);leaf=right;
        }
    }
    let nodes=N::from_scopes(&scopes);
    let selected=SelectQuery::new("School").with_request_scope(leaf.clone());
    let mut copy=selected.clone();copy.clear_request_scope();
    json!({"operation_comment":operation.comment(),"operation_debug":format!("{operation:?}"),
        "root_debug":format!("{root:?}"),"leaf_debug":format!("{leaf:?}"),"tree":N::to_json_value(&nodes),
        "same_copy":leaf.clone()==leaf,"root_matches":leaf.root_request()==&root,
        "chain":leaf.trace_chain().into_iter().map(|node|json!({"kind":format!("{:?}",node.kind),"name":node.entity_type,"detail":node.comment})).collect::<Vec<_>>(),
        "copy_scope_cleared":selected.request_scope().is_some()&&copy.request_scope().is_none(),
        "bound_comment":selected.comment,"bound_purpose":selected.purpose})
}
fn main() {
    std::panic::set_hook(Box::new(|_|{}));
    for line in io::stdin().lock().lines() {
        let input:J=serde_json::from_str(&line.unwrap()).unwrap();
        println!("{}",observe(&input));
    }
}
