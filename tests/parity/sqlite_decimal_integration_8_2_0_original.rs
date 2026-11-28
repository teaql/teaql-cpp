//! Public compiler, Context schema and typed executor observations; no source patching.
use std::{collections::BTreeMap, io::{self, BufRead}, str::FromStr, sync::Arc};
use serde_json::{Value as J, json};
use teaql_core::{Aggregate, AggregateFunction, BinaryOp, DataType, EntityDescriptor, Expr,
                 ExprFunction, InsertCommand, OrderBy, PropertyDescriptor, QueryIntent,
                 RelationDescriptor, SelectQuery, Value};
use teaql_data_service::{QueryExecutor, QueryRequest, StreamQueryExecutor};
use teaql_provider_sqlite::{SqliteDialect, SqliteMutationExecutor, SqliteProviderExt};
use teaql_runtime::{InMemoryMetadataStore, RuntimeLogger, RuntimeLoggingOptions, UserContext};
use teaql_sql::{DatabaseKind, SqlBindings, SqlDialect};
use futures_util::StreamExt;

fn option<'a>(input: &'a J, key: &str, fallback: &'a str) -> &'a str {
    input.get(key).and_then(J::as_str).unwrap_or(fallback)
}
macro_rules! named {
    ($name:expr, $ty:ident; $($variant:ident),+ $(,)?) => {
        match $name { $(stringify!($variant) => $ty::$variant,)+ _ => panic!("Unknown fixture enum") }
    };
}
fn data_type(name: &str) -> DataType {
    named!(name, DataType; Bool, I64, U64, F64, Decimal, Text, LargeText, Json, Date, Timestamp, Binary)
}
fn literal(input: &J) -> Value {
    let text = || input["value"].as_str().unwrap();
    match input["kind"].as_str().unwrap() {
        "decimal" => Value::Decimal(rust_decimal::Decimal::from_str(text()).unwrap()),
        "i64" => Value::I64(text().parse().unwrap()),
        "u64" => Value::U64(text().parse().unwrap()),
        "f64" => Value::F64(text().parse().unwrap()),
        "text" => Value::Text(text().into()),
        "bool" => Value::Bool(input["value"].as_bool().unwrap()),
        "null" => Value::Null,
        "typed_null" => Value::TypedNull(data_type(text())),
        "list" => Value::List(input["value"].as_array().unwrap().iter().map(literal).collect()),
        _ => panic!("Unknown fixture literal"),
    }
}
fn expression(input: &J) -> Expr {
    match input["kind"].as_str().unwrap() {
        "column" => Expr::column(input["value"].as_str().unwrap()),
        "function" => Expr::Function {
            function: named!(input["function"].as_str().unwrap(), ExprFunction; Soundex, Gbk, Count, Sum, Avg, Min, Max, Stddev, StddevPop, VarSamp, VarPop, BitAnd, BitOr, BitXor, Identity, CountDistinct),
            args: input["args"].as_array().unwrap().iter().map(expression).collect(),
        },
        "binary" => Expr::Binary {
            left: Box::new(expression(&input["args"][0])),
            op: named!(input["op"].as_str().unwrap(), BinaryOp; Eq, Ne, Gt, Gte, Lt, Lte, Like, NotLike, In, NotIn, InLarge, NotInLarge),
            right: Box::new(expression(&input["args"][1])),
        },
        "between" => Expr::Between {
            expr: Box::new(expression(&input["args"][0])),
            lower: Box::new(expression(&input["args"][1])),
            upper: Box::new(expression(&input["args"][2])),
        },
        _ => Expr::Value(literal(input)),
    }
}
fn descriptor(input: &J) -> EntityDescriptor {
    let ty = data_type(option(input, "type", "Decimal"));
    let mut amount = PropertyDescriptor::new("amount", ty).column_name(option(input, "column", "amount"));
    let setting = |key: &str, fallback| input.get(key).map(|v| v.as_u64().map(|n| n as u32)).unwrap_or(
        if ty == DataType::Decimal { Some(fallback) } else { None });
    if let Some(value) = setting("precision", 19) { amount = amount.numeric_precision(value); }
    if let Some(value) = setting("scale", 7) { amount = amount.numeric_scale(value); }
    let mut entity = EntityDescriptor::new("Amount").table_name("amounts")
        .property(PropertyDescriptor::new("id", DataType::I64).id().not_null()).property(amount)
        .property(PropertyDescriptor::new("other", DataType::I64))
        .property(PropertyDescriptor::new("real", DataType::F64))
        .property(PropertyDescriptor::new("flag", DataType::Bool))
        .property(PropertyDescriptor::new("text", DataType::Text))
        .property(PropertyDescriptor::new("bucket", DataType::Text));
    if input.get("mask").and_then(J::as_bool).unwrap_or(false) {
        entity = entity.audit_mask_fields(vec!["amount".into()]);
    }
    if option(input, "form", "") == "layered" {
        entity = entity.relation(RelationDescriptor::new("owner", "Bucket").local_key("other"));
    }
    entity
}
fn rows(rows: Vec<teaql_core::CompactRow>) -> J {
    json!(rows.into_iter().map(|row| row.into_map().into_iter()
        .map(|(name, value)| (name, format!("{value:?}"))).collect::<BTreeMap<_, _>>()).collect::<Vec<_>>())
}
fn observe(input: &J) -> J {
    let entity = descriptor(input);
    let mode = option(input, "mode", "");
    let mut bindings = SqlBindings::new();
    let mut output = json!({});
    if ["expression", "aggregate", "order", "schema_type", "column", "create"].contains(&mode) {
        let result = match mode {
            "expression" => SqliteDialect.compile_expr(&entity, &expression(&input["expr"]), &mut bindings),
            "aggregate" => {
                let function = named!(input["function"].as_str().unwrap(), AggregateFunction; Count, CountDistinct, Sum, Avg, Min, Max, Stddev, StddevPop, VarSamp, VarPop, BitAnd, BitOr, BitXor);
                SqliteDialect.aggregate_call_sql_for(&entity, &Aggregate::new(function, "amount", "answer"),
                                                     &SqliteDialect.column_sql(&entity, "amount").unwrap())
            },
            "order" => {
                let expr = expression(&input["expr"]);
                let order = if option(input, "direction", "Asc") == "Asc" { OrderBy::asc_expr(expr) } else { OrderBy::desc_expr(expr) };
                SqliteDialect.order_by_sql(&entity, &order, &mut bindings)
            },
            "schema_type" => {
                let p = entity.property_by_name("amount").unwrap();
                SqliteDialect.schema_type_sql(p.data_type, p)
            },
            "column" => SqliteDialect.column_definition_sql(entity.property_by_name("amount").unwrap()),
            "create" => SqliteDialect.compile_create_table(&entity),
            _ => unreachable!(),
        };
        match result { Ok(sql) => output["sql"] = json!(sql), Err(error) => output["error"] = json!(error.to_string()) }
    } else {
        let provider = SqliteMutationExecutor::from_connection(rusqlite::Connection::open_in_memory().unwrap());
        provider.table_exists("absent_integration_table").unwrap();
        if let Some(setup) = input.get("setup").and_then(J::as_array) {
            let connection = provider.connection();
            let connection = connection.lock().unwrap();
            for sql in setup { connection.execute_batch(sql.as_str().unwrap()).unwrap(); }
        }
        let mut metadata = InMemoryMetadataStore::new().with_entity(entity.clone());
        let layered = option(input, "form", "") == "layered";
        if layered {
            metadata = metadata.with_entity(EntityDescriptor::new("Bucket").table_name("bucket_roots")
                .property(PropertyDescriptor::new("id", DataType::I64).id().not_null())
                .property(PropertyDescriptor::new("name", DataType::Text)));
        }
        let logger = RuntimeLogger::new(RuntimeLoggingOptions {
            environment: Some(BTreeMap::from([("TEAQL_LOG_ENDPOINT".into(), "decimal_integration_bootstrap.log".into())])),
            ..Default::default()
        }).unwrap();
        let mut context = UserContext::new_with_logger(Arc::new(logger)).with_metadata(metadata.clone());
        context.use_sqlite_provider(provider.clone());
        if mode == "ensure" || mode == "execute" {
            if let Err(error) = futures_executor::block_on(context.ensure_schema()) {
                output["error"] = json!(error.to_string());
            } else if mode == "ensure" && input.get("repeat").and_then(J::as_bool).unwrap_or(false) {
                if let Err(error) = futures_executor::block_on(context.ensure_schema()) { output["error"] = json!(error.to_string()); }
            }
        }
        if mode == "ensure" {
            let connection = provider.connection();
            let connection = connection.lock().unwrap();
            let names = connection.prepare("PRAGMA table_info(amounts)").unwrap()
                .query_map([], |row| row.get::<_, String>(1)).unwrap().collect::<Result<Vec<_>, _>>().unwrap();
            output["schema"] = json!(names);
            output["autocommit"] = json!(connection.is_autocommit());
        } else if mode == "raw" {
            let query = teaql_sql::CompiledQuery { sql: input["sql"].as_str().unwrap().into(), params: vec![], comment: None, log_context: Default::default() };
            match provider.fetch_all_compact(&query) { Ok(value) => output["rows"] = rows(value), Err(error) => output["error"] = json!(error.to_string()) }
        } else if mode == "execute" && output.get("error").is_none() {
            if layered { provider.connection().lock().unwrap().execute_batch("INSERT INTO bucket_roots VALUES(1,'joined'),(2,'joined')").unwrap(); }
            for (index, amount) in ["3.50", "10.25", "123456789012.3456789"].iter().enumerate() {
                let command = InsertCommand::new("Amount").value("id", (index+1) as i64)
                    .value("amount", Value::Decimal(rust_decimal::Decimal::from_str(amount).unwrap()))
                    .value("bucket", if index<2 { "A" } else { "B" }).value("other", if index<2 {1_i64} else {2_i64});
                provider.execute(&SqliteDialect.compile_insert(&entity, &command).unwrap()).unwrap();
            }
            let form = option(input, "form", "list");
            let mut query = if layered {
                SelectQuery::new("Amount").group_by("other").sum("amount", "total")
                    .object_group_by("owner", "other", SelectQuery::new("Bucket").group_by("name").count("owners"))
            } else if ["group", "having", "order"].contains(&form) {
                let mut query = SelectQuery::new("Amount").group_by("bucket").sum("amount", "total")
                    .min("amount", "smallest").max("amount", "largest").count_field("amount", "items");
                if form == "having" { query = query.having(Expr::gt("total", Value::Decimal(rust_decimal::Decimal::from_str("10").unwrap()))); }
                query.order_asc(if form == "order" { "total" } else { "bucket" })
            } else if form == "expression" {
                SelectQuery::new("Amount").project_expr("total", Expr::sum_expr(Expr::column("amount")))
            } else {
                let mut query = SelectQuery::new("Amount").projects(["id", "amount"]).order_asc("amount");
                if form == "filter" { query = query.filter(Expr::gt("amount", Value::Decimal(rust_decimal::Decimal::from_str("3.50").unwrap()))); }
                if form == "in" { query = query.filter(Expr::in_list("amount", [Value::Decimal(rust_decimal::Decimal::from_str("3.5").unwrap()), Value::Decimal(rust_decimal::Decimal::from_str("10.25").unwrap())])); }
                query
            };
            query = query.comment("Compare exact Decimal application query").purpose("Verify SQL, storage and typed rows");
            if !layered {
                match SqliteDialect.compile_select(&entity, &query) {
                    Ok(compiled) => output["sql"] = json!(compiled.sql),
                    Err(error) => { output["error"] = json!(error.to_string()); return output; }
                }
            }
            let service = teaql_sql::SqlDataServiceExecutor::new(SqliteDialect, provider, metadata);
            let request = QueryRequest { query, trace_chain: vec![], intent: QueryIntent::new("Compare exact Decimal application query", "Verify SQL, storage and typed rows").unwrap(), capture_debug_query: false, capture_execution_metadata: false };
            if form == "stream" || form == "early" {
                let mut stream = service.query_stream(request, 1);
                let mut all = Vec::new(); let mut chunks = Vec::new();
                futures_executor::block_on(async {
                    while let Some(item) = stream.next().await {
                        match item {
                            Ok(chunk) => { chunks.push(chunk.rows.len()); all.extend(chunk.rows); },
                            Err(error) => { output["error"] = json!(error.to_string()); break; }
                        }
                        if form == "early" { break; }
                    }
                });
                drop(stream);
                output["chunks"] = json!(chunks); output["rows"] = rows(all);
            } else {
                match futures_executor::block_on(service.query(request)) {
                    Ok(result) => output["rows"] = rows(result.rows), Err(error) => output["error"] = json!(error.to_string())
                }
            }
        }
    }
    if ["expression", "aggregate", "order"].contains(&mode) {
        output["policies"] = json!(bindings.log_context(DatabaseKind::Sqlite).parameter_policies.iter().map(|v|format!("{v:?}")).collect::<Vec<_>>());
        output["params"] = json!(bindings.into_values().iter().map(|v|format!("{v:?}")).collect::<Vec<_>>());
    }
    output
}
fn main() {
    let bootstrap = std::path::Path::new("decimal_integration_bootstrap.log");
    assert!(!bootstrap.exists(), "The observer requires an empty owned directory");
    for line in io::stdin().lock().lines() {
        let input: J = serde_json::from_str(&line.unwrap()).unwrap();
        println!("{}", json!({"name":input["name"],"output":observe(&input["input"])}));
    }
    if bootstrap.exists() { std::fs::remove_file(bootstrap).unwrap(); }
}
