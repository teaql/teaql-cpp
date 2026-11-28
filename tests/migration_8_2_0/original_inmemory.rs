use serde_json::{Value as Json, json};
use std::{collections::BTreeMap, io::{self, BufRead}};
use teaql_core::{Aggregate, AggregateFunction, BinaryOp, CompactRow, DataType, Decimal, Expr,
    ExprFunction, OrderBy, SelectQuery, Slice, SortDirection, Value};
use teaql_data_service::{DataServiceOperation, SqlLogContext};
use teaql_runtime::inmemory_engine::{ExprEvaluator, InMemoryQueryEngine};

fn text(value: &Json) -> &str { value.as_str().expect("fixture string") }

fn decode(value: &Json) -> Value {
    let data = &value["value"];
    match text(&value["kind"]) {
        "null" => Value::Null,
        "typed_null" => Value::TypedNull(DataType::Text),
        "bool" => Value::Bool(data.as_bool().unwrap()),
        "i64" => Value::I64(text(data).parse().unwrap()),
        "u64" => Value::U64(text(data).parse().unwrap()),
        "f64" => Value::F64(match text(data) {
            "NaN" => f64::NAN, "inf" => f64::INFINITY, "-inf" => f64::NEG_INFINITY,
            other => other.parse().unwrap(),
        }),
        "decimal" => {
            let mut number: Decimal = text(data).parse().unwrap();
            if let Some(scale) = value.get("rescale") { number.rescale(scale.as_u64().unwrap().try_into().unwrap()); }
            Value::Decimal(number)
        }
        "text" => Value::Text(text(data).into()),
        "date" => Value::Date(chrono::NaiveDate::parse_from_str(text(data), "%Y-%m-%d").unwrap()),
        "timestamp" => Value::Timestamp(teaql_core::time::Timestamp(text(data).parse().unwrap())),
        "json" => Value::Json(data.clone()),
        "list" => Value::List(data.as_array().unwrap().iter().map(decode).collect()),
        "object" => Value::Object(data.as_object().unwrap().iter().map(|(key, item)| (key.clone(), decode(item))).collect()),
        "binary" => {
            let mut output = Vec::new();
            let mut pending = 0_u32;
            let mut bits = 0;
            for byte in text(data).bytes().take_while(|byte| *byte != b'=') {
                let digit = match byte {
                    b'A'..=b'Z' => byte - b'A', b'a'..=b'z' => byte - b'a' + 26,
                    b'0'..=b'9' => byte - b'0' + 52, b'+' => 62, b'/' => 63,
                    _ => panic!("invalid fixture Base64"),
                };
                pending = (pending << 6) | u32::from(digit);
                bits += 6;
                if bits >= 8 { bits -= 8; output.push((pending >> bits) as u8); }
            }
            Value::Binary(output)
        }
        _ => panic!("unknown fixture value"),
    }
}

fn expression(value: &Json) -> Expr {
    let args = || value.get("args").map(|items| items.as_array().unwrap().iter().map(expression).collect::<Vec<_>>()).unwrap_or_default();
    match text(&value["kind"]) {
        "column" => Expr::Column(text(&value["name"]).into()),
        "value" => Expr::Value(decode(&value["literal"])),
        "identity" => Expr::Function {function: ExprFunction::Identity, args: args()},
        "function" => Expr::Function {function: ExprFunction::Soundex, args: args()},
        "binary" => {
            let mut parts = args().into_iter();
            let op = match value["op"].as_u64().unwrap() {
                0 => BinaryOp::Eq, 1 => BinaryOp::Ne, 2 => BinaryOp::Gt, 3 => BinaryOp::Gte,
                4 => BinaryOp::Lt, 5 => BinaryOp::Lte, 6 => BinaryOp::Like, 7 => BinaryOp::NotLike,
                8 => BinaryOp::In, 9 => BinaryOp::NotIn, 10 => BinaryOp::InLarge, 11 => BinaryOp::NotInLarge,
                _ => panic!("invalid fixture operator"),
            };
            Expr::Binary {left: Box::new(parts.next().unwrap()), op, right: Box::new(parts.next().unwrap())}
        }
        "and" => Expr::And(args()), "or" => Expr::Or(args()),
        "not" => Expr::Not(Box::new(args().remove(0))),
        "isnull" => Expr::IsNull(Box::new(args().remove(0))),
        "notnull" => Expr::IsNotNull(Box::new(args().remove(0))),
        "between" => {
            let mut parts = args().into_iter();
            Expr::Between {expr: Box::new(parts.next().unwrap()), lower: Box::new(parts.next().unwrap()), upper: Box::new(parts.next().unwrap())}
        }
        // No corpus case constructs SubQuery, whose entity binding is a separate contract.
        _ => panic!("unknown fixture expression"),
    }
}

fn row(input: &Json) -> CompactRow {
    CompactRow::from_map(input.as_array().unwrap().iter().map(|item| {
        let pair = item.as_array().unwrap();
        (text(&pair[0]).into(), decode(&pair[1]))
    }).collect::<BTreeMap<_, _>>())
}

fn aggregate(name: &str) -> AggregateFunction {
    match name {
        "count" => AggregateFunction::Count, "distinct" => AggregateFunction::CountDistinct,
        "sum" => AggregateFunction::Sum, "avg" => AggregateFunction::Avg,
        "min" => AggregateFunction::Min, "max" => AggregateFunction::Max,
        "stddev" => AggregateFunction::Stddev, "stddev_pop" => AggregateFunction::StddevPop,
        "var_samp" => AggregateFunction::VarSamp, "var_pop" => AggregateFunction::VarPop,
        "bit_and" => AggregateFunction::BitAnd, "bit_or" => AggregateFunction::BitOr,
        "bit_xor" => AggregateFunction::BitXor, _ => panic!("unknown fixture aggregate"),
    }
}

fn observe(input: &Json) -> Json {
    if text(&input["op"]) == "eval" {
        let expr = expression(&input["expr"]);
        let row = row(&input["row"]);
        return json!({"eval": ExprEvaluator::eval(&expr, &row), "value": format!("{:?}", ExprEvaluator::resolve(&expr, &row))});
    }
    let specification = &input["query"];
    let mut query = SelectQuery::new("Item");
    query.filter = specification.get("filter").map(expression);
    query.having = specification.get("having").map(expression);
    for (name, output) in [("groups", &mut query.group_by), ("projection", &mut query.projection)] {
        if let Some(fields) = specification.get(name) { *output = fields.as_array().unwrap().iter().map(|item| text(item).into()).collect(); }
    }
    if let Some(aggregates) = specification.get("aggregates") {
        query.aggregates = aggregates.as_array().unwrap().iter().map(|item| Aggregate::new(aggregate(text(&item[0])), text(&item[1]), text(&item[2]))).collect();
    }
    if let Some(order) = specification.get("order") {
        query.order_by = order.as_array().unwrap().iter().map(|item| OrderBy {field: text(&item[0]).into(), direction: if item[1].as_bool().unwrap() {SortDirection::Desc} else {SortDirection::Asc}, expr: None}).collect();
    }
    if let Some(slice) = specification.get("slice") {
        query.slice = Some(Slice {offset: slice[0].as_u64().unwrap(), limit: slice[1].as_u64()});
    }
    let rows = input["rows"].as_array().unwrap().iter().map(row).collect();
    match InMemoryQueryEngine::execute(&query, rows) {
        Err(error) => json!({"ok": false, "error": {"code": error.code(), "field": error.field, "alias": error.alias, "display": error.to_string()}}),
        Ok(result) => {
            let rows: Vec<_> = result.rows.iter().map(|row| row.iter().map(|(name, value)| json!([name, format!("{value:?}")])).collect::<Vec<_>>()).collect();
            let metadata = &result.metadata;
            json!({"ok": true, "rows": rows, "metadata": {"backend": metadata.backend,
                "result_count": metadata.result_count, "query": metadata.operation == DataServiceOperation::Query,
                "timestamps_ordered": metadata.started_at <= metadata.ended_at,
                "default_auxiliary": metadata.statements.is_empty() && metadata.sql_log == SqlLogContext::default() && metadata.debug_query.is_none() && metadata.affected_rows.is_none() && metadata.trace_chain.is_empty() && metadata.comment.is_none() && metadata.backend_request_id.is_none() && metadata.parameterized_query.is_none() && metadata.params.is_empty()}})
        }
    }
}

fn main() {
    for line in io::stdin().lock().lines() {
        let input: Json = serde_json::from_str(&line.unwrap()).unwrap();
        println!("{}", observe(&input));
    }
}
