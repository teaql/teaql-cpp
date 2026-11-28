//! Public-API observations. Production Core sources remain byte-identical.
use serde_json::{json, Value as J};
use std::io::{self, BufRead};
use teaql_core::{Aggregate, AggregateFunction as A, DataType as T, EntityDescriptor as D,
    Expr, ExprFunction as F, NamedExpr, OrderBy, PropertyDescriptor as P,
    RelationDescriptor as R, SelectQuery, Value};
use teaql_core::aggregation_plan::{StatisticalPlan, statistical_query_graph, has_nested_statistics};

fn ty(s: &str) -> T {
    match s { "Bool" => T::Bool, "I64" => T::I64, "U64" => T::U64, "F64" => T::F64,
        "Decimal" => T::Decimal, "Text" => T::Text, "LargeText" => T::LargeText,
        "Json" => T::Json, "Date" => T::Date, "Timestamp" => T::Timestamp, "Binary" => T::Binary,
        _ => panic!("unknown type") }
}
fn fun(s: &str) -> F {
    match s { "Count" => F::Count, "CountDistinct" => F::CountDistinct, "Sum" => F::Sum,
        "Avg" => F::Avg, "Min" => F::Min, "Max" => F::Max, "Stddev" => F::Stddev,
        "StddevPop" => F::StddevPop, "VarSamp" => F::VarSamp, "VarPop" => F::VarPop,
        "BitAnd" => F::BitAnd, "BitOr" => F::BitOr, "BitXor" => F::BitXor,
        "Identity" => F::Identity, "Soundex" => F::Soundex, "Gbk" => F::Gbk, _ => panic!("unknown function") }
}
fn agg(s: &str) -> A {
    match fun(s) { F::Count => A::Count, F::CountDistinct => A::CountDistinct, F::Sum => A::Sum,
        F::Avg => A::Avg, F::Min => A::Min, F::Max => A::Max, F::Stddev => A::Stddev,
        F::StddevPop => A::StddevPop, F::VarSamp => A::VarSamp, F::VarPop => A::VarPop,
        F::BitAnd => A::BitAnd, F::BitOr => A::BitOr, F::BitXor => A::BitXor, _ => panic!("not aggregate") }
}
fn items<'a>(input: &'a J, key: &str) -> &'a [J] {
    input.get(key).and_then(J::as_array).map(Vec::as_slice).unwrap_or(&[])
}
fn txt<'a>(input: &'a J, key: &str, default: &'a str) -> &'a str {
    input.get(key).and_then(J::as_str).unwrap_or(default)
}
fn literal(v: &J) -> Value {
    let data = &v["value"];
    match txt(v, "kind", "null") {
        "null" => Value::Null, "typed_null" => Value::TypedNull(ty(txt(v, "type", "Text"))),
        "i64" => Value::I64(data.as_str().unwrap().parse().unwrap()),
        "u64" => Value::U64(data.as_str().unwrap().parse().unwrap()),
        "f64" => Value::F64(data.as_str().unwrap().parse().unwrap()),
        "decimal" => Value::Decimal(data.as_str().unwrap().parse().unwrap()),
        "text" => Value::Text(data.as_str().unwrap().into()), "bool" => Value::Bool(data.as_bool().unwrap()),
        "json" => Value::Json(data.clone()), "binary" => Value::Binary(vec![1, 2]),
        "list" => Value::List(vec![Value::I64(1)]), _ => panic!("unknown literal") }
}
fn expression(v: &J, descriptors: &[D]) -> Expr {
    let args = || items(v, "args").iter().map(|arg| expression(arg, descriptors)).collect::<Vec<_>>();
    let mut expr = match txt(v, "kind", "column") {
        "column" => Expr::column(txt(v, "name", "value")),
        "value" => Expr::value(literal(&v["literal"])),
        "function" => Expr::function(fun(txt(v, "name", "Identity")), args()),
        "and" => Expr::And(args()), "or" => Expr::Or(args()), "not" => Expr::Not(Box::new(args().remove(0))),
        "subquery" => {
            let query = request(&v["query"], descriptors);
            let entity = descriptors.iter().find(|d| d.name == query.entity).unwrap().clone();
            Expr::in_subquery("id", entity, query, txt(v, "field", "id"))
        }
        _ => panic!("unknown expression")
    };
    for _ in 0..v.get("identity_wrap").and_then(J::as_u64).unwrap_or(0) { expr = Expr::identity(expr); }
    expr
}
fn request(v: &J, descriptors: &[D]) -> SelectQuery {
    let mut q = SelectQuery::new(txt(v, "entity", "Scalar"));
    for s in items(v, "group") { q = q.group_by(s.as_str().unwrap()); }
    for s in items(v, "project") { q = q.project(s.as_str().unwrap()); }
    for p in items(v, "group_expr") { q = q.group_by_expr(p[0].as_str().unwrap(), expression(&p[1], descriptors)); }
    for p in items(v, "expr") { q = q.project_expr(p[0].as_str().unwrap(), expression(&p[1], descriptors)); }
    for p in items(v, "aggregate_expr") { q = q.aggregate_expression(NamedExpr::new(p[0].as_str().unwrap(), expression(&p[1], descriptors))); }
    for a in items(v, "aggregates") { q = q.aggregate(Aggregate::new(agg(a[0].as_str().unwrap()), a[1].as_str().unwrap(), a[2].as_str().unwrap())); }
    for p in items(v, "parents") { q = q.object_group_by(p[0].as_str().unwrap(), p[1].as_str().unwrap(), request(&p[2], descriptors)); }
    if let Some(e) = v.get("filter") { q = q.filter(expression(e, descriptors)); }
    if let Some(e) = v.get("having") { q = q.having(expression(e, descriptors)); }
    if let Some(e) = v.get("order") { q = q.order_by(OrderBy::asc_expr(expression(e, descriptors))); }
    if let Some(c) = v.get("comment") { q = q.comment(c.as_str().unwrap()); }
    if let Some(c) = v.get("purpose") { q = q.purpose(c.as_str().unwrap()); }
    if let Some(n) = v.get("limit") { q = q.limit(n.as_u64().unwrap()); }
    if let Some(n) = v.get("offset") { q = q.offset(n.as_u64().unwrap()); }
    q
}
fn observe(input: &J) -> J {
    let mut descriptors = vec![
        D::new("Scalar").property(P::new("id", T::I64).id()).property(P::new("value", ty(txt(input, "value_type", "I64"))).column_name("Legacy Value")),
        D::new("School").property(P::new("id", T::I64).id()).property(P::new("capacity", T::I64).column_name("Legacy Capacity"))
            .property(P::new("kind_id", T::I64).column_name("Legacy Kind Key")).relation(R::new("kind", "Kind").local_key("kind_id")),
        D::new("Kind").property(P::new("id", T::I64).id()).property(P::new("name", T::Text).column_name("Legacy Kind Label"))
            .property(P::new("ordinal", T::I64)).property(P::new("platform_id", T::I64)).relation(R::new("platform", "Platform").local_key("platform_id")),
        D::new("Platform").property(P::new("id", T::I64).id()).property(P::new("name", T::Text))];
    match txt(input, "metadata", "") {
        "many" => descriptors[1].relations[0].many = true,
        "foreign" => descriptors[1].relations[0].foreign_key = "name".into(),
        "service" => descriptors[2].data_service = Some("other".into()),
        "no_id" => descriptors[0].properties[0].is_id = false,
        _ => ()
    }
    let q = request(&input["query"], &descriptors);
    let before = q.clone();
    let graph = match statistical_query_graph(&q) {
        Ok(g) => json!({"entities": g.iter().map(|q| &q.entity).collect::<Vec<_>>()}), Err(e) => json!({"error": e.to_string()}) };
    let nested = match has_nested_statistics(&q) { Ok(n) => json!(n), Err(e) => json!({"error": e.to_string()}) };
    let plan = match StatisticalPlan::build(&q, |name| descriptors.iter().find(|d| d.name == name)) {
        Err(e) => json!({"error": e.to_string()}),
        Ok(p) => json!({
            "layers": p.layers.iter().map(|l| json!({"entity": l.descriptor.name, "path": l.output_path,
                "identity": l.identity_field, "incoming": l.incoming.as_ref().map(|e| json!([e.source_layer, e.source_field, e.target_field])),
                "fields": l.descriptor.properties.iter().map(|f| json!([f.name, format!("{:?}", f.data_type), f.column_name])).collect::<Vec<_>>(),
                "comment": l.request.comment, "purpose": l.request.purpose, "projection": l.request.projection,
                "groups": l.request.group_by, "slice": l.request.slice.as_ref().map(|s| json!([s.limit, s.offset]))})).collect::<Vec<_>>(),
            "dimensions": p.dimensions.iter().map(|d| json!({"owner": d.owner_layer, "field": d.field, "path": d.output_path,
                "expression": d.expression.as_ref().map(|e| format!("{e:?}")), "type": format!("{:?}", d.result_type)})).collect::<Vec<_>>(),
            "measures": p.measures.iter().map(|m| json!({"owner": m.owner_layer, "aggregate": format!("{:?}", m.aggregate.function),
                "field": m.aggregate.field, "alias": m.aggregate.alias, "path": m.output_path,
                "operand": m.operand.as_ref().map(|e| format!("{e:?}")), "input_field": m.input_field,
                "input_type": format!("{:?}", m.input_type), "all_rows": m.all_rows()})).collect::<Vec<_>>() })
    };
    json!({"plan": plan, "graph": graph, "nested": nested, "unchanged": q == before,
        "aggregate_projection": q.has_aggregate_projection(), "layered": q.has_layered_statistics(),
        "requires_plan": q.requires_statistical_plan(), "expression_count": q.expr_projection.len()})
}
fn main() {
    for line in io::stdin().lock().lines() {
        let input: J = serde_json::from_str(&line.unwrap()).unwrap();
        println!("{}", observe(&input));
    }
}
