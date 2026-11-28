//! Public joined metadata, compiler, Context schema, read and identity observations.
use futures_util::StreamExt;
use serde_json::{Value as J, json};
use std::{
    collections::BTreeMap,
    io::{self, BufRead},
    sync::{Arc, Mutex},
};
use teaql_core::{
    DataType, Entity, EntityDescriptor as D, Expr, PropertyDescriptor as P, QueryIntent,
    RelationDescriptor, SelectQuery,
};
use teaql_data_service::{QueryExecutor, QueryRequest, SqlIntentRedactions, StreamQueryExecutor};
use teaql_provider_sqlite::{SqliteDialect, SqliteMutationExecutor, SqliteProviderExt};
use teaql_runtime::{
    InMemoryMetadataStore, InternalIdGenerator, RuntimeError, RuntimeLogger, RuntimeLoggingOptions,
    UserContext,
};
use teaql_sql::{SqlDataServiceExecutor, SqlDialect};

fn option<'a>(input: &'a J, key: &str, fallback: &'a str) -> &'a str {
    input.get(key).and_then(J::as_str).unwrap_or(fallback)
}
fn flag(input: &J, key: &str, fallback: bool) -> bool {
    input.get(key).and_then(J::as_bool).unwrap_or(fallback)
}
fn depth(input: &J) -> usize {
    input.get("depth").and_then(J::as_u64).unwrap_or(2) as usize
}
fn node_name(index: usize) -> String {
    match index {
        0 => "School".into(),
        1 => "Academy".into(),
        2 => "TrainingAcademy".into(),
        _ => format!("Layer{index}"),
    }
}
fn own_field(index: usize) -> String {
    match index {
        1 => "campus".into(),
        2 => "specialty".into(),
        _ => format!("field_{}", node_name(index)),
    }
}
fn mapped<'a>(input: &J, name: &'a str) -> &'a str {
    match (option(input, "columns", "default"), name) {
        ("legacy", "id") => "Legacy ID",
        ("legacy", "version") => "Revision",
        ("legacy", "name") => "Legacy Name",
        ("unicode", "id") => "编号",
        ("unicode", "version") => "版本",
        ("unicode", "name") => "校名",
        _ => name,
    }
}
fn descriptors(input: &J) -> Vec<D> {
    let mut result: Vec<D> = Vec::new();
    let invalid = option(input, "invalid", "");
    let style = option(input, "style", "declared");
    for index in 0..=depth(input) {
        let mut node = D::new(node_name(index));
        if index == 0 {
            if invalid != "missing_id" {
                node = node.property(
                    P::new("id", DataType::I64)
                        .column_name(mapped(input, "id"))
                        .id()
                        .not_null(),
                );
            }
            if invalid != "missing_version" {
                node = node.property(
                    P::new("version", DataType::I64)
                        .column_name(mapped(input, "version"))
                        .version()
                        .not_null(),
                );
            }
            node = node
                .property(P::new("name", DataType::Text).column_name(mapped(input, "name")))
                .property(P::new("password", DataType::Text))
                .property(
                    P::new("fee", DataType::Decimal)
                        .numeric_precision(19)
                        .numeric_scale(7),
                )
                .relation(
                    RelationDescriptor::new("root_link", "External")
                        .local_key("id")
                        .detached(),
                );
        } else {
            let field = own_field(index);
            if style == "full" {
                for property in &result.last().unwrap().properties {
                    node = node.property(property.clone());
                }
                for relation in &result.last().unwrap().relations {
                    node = node.relation(relation.clone());
                }
            }
            if style == "before" {
                node = node.property(P::new(&field, DataType::Text));
            }
            node = node.inherits(result.last().unwrap().clone());
            if style != "before" {
                node = node.property(P::new(&field, DataType::Text));
            }
            node = node.relation(
                RelationDescriptor::new("own_link", "External")
                    .local_key(field)
                    .detached(),
            );
            if index == depth(input) && invalid == "repeated_name" {
                node.name = result[0].name.clone();
            }
            if index == depth(input) && invalid == "repeated_table" {
                node.table_name = result[0].table_name.clone();
            }
            if index == depth(input) && invalid == "duplicate_column" {
                node.properties.last_mut().unwrap().column_name = mapped(input, "id").into();
            }
        }
        if flag(input, "hints", true) && index < depth(input) {
            let child = D::new(node_name(index + 1));
            node = node.inheritance_child(
                child.name.clone(),
                child.table_name.clone(),
                mapped(input, "id"),
            );
        }
        if option(input, "route", "default") == "named" {
            node = node.data_service("edge");
        }
        if index == depth(input) && invalid == "cross_route" {
            node = node.data_service("other");
        }
        let policy = option(
            input,
            if index == 0 {
                "root_policy"
            } else {
                "child_policy"
            },
            "plain",
        );
        if policy != "unknown" {
            node = node.audit_mask_fields(vec![]);
        }
        if policy == "mask" {
            node = node.audit_mask_fields(vec![if index == 0 {
                "name".into()
            } else {
                "campus".into()
            }]);
        }
        result.push(node);
    }
    if ["incompatible_column", "incompatible_type"].contains(&invalid) {
        for property in &mut result.last_mut().unwrap().properties {
            if property.name == "name" {
                if invalid == "incompatible_column" {
                    property.column_name = "wrong".into();
                } else {
                    property.data_type = DataType::I64;
                }
            }
        }
    }
    result
}
fn describe(entity: &D) -> J {
    json!({"name":entity.name,"table":entity.table_name,"root":entity.inheritance_root().name,
        "fields":entity.properties.iter().map(|p|json!({"name":p.name,"column":p.column_name,"type":format!("{:?}",p.data_type),"id":p.is_id,"version":p.is_version,"nullable":p.nullable})).collect::<Vec<_>>(),
        "relations":entity.relations.iter().map(|r|r.name.clone()).collect::<Vec<_>>(),
        "children":entity.inheritance_children.iter().map(|c|json!({"name":c.name,"table":c.table_name,"id":c.id_column})).collect::<Vec<_>>()})
}
fn rows(rows: Vec<teaql_core::CompactRow>) -> J {
    json!(
        rows.into_iter()
            .map(|row| row
                .into_map()
                .into_iter()
                .map(|(k, v)| (k, format!("{v:?}")))
                .collect::<BTreeMap<_, _>>())
            .collect::<Vec<_>>()
    )
}
fn query(entity: &D, root: &D, form: &str) -> SelectQuery {
    let mut query = SelectQuery::new(&entity.name);
    query = match form {
        "select" => query.projects(["id", "name"]),
        "group" => query.group_by("name").count("items"),
        "decimal" => query.group_by("name").sum("fee", "total"),
        "filter" => query.filter(Expr::eq("name", "value")),
        "search" => query.search_with_text("val"),
        "partition" => query.partition_by("name").page(0, 1),
        "membership" => query.filter(Expr::in_subquery(
            "id",
            root.clone(),
            SelectQuery::new(&root.name).project("id"),
            "id",
        )),
        _ => query,
    };
    query
        .order_asc(if ["group", "decimal"].contains(&form) {
            "name"
        } else {
            "id"
        })
        .comment("Read joined inheritance")
        .purpose("Verify declaring storage and shared identity")
}
#[derive(Clone)]
struct Schema(Vec<D>);
impl teaql_data_service::SchemaProvider for Schema {
    fn get_entity(&self, name: &str) -> Option<Arc<D>> {
        self.0
            .iter()
            .find(|d| d.name == name)
            .cloned()
            .map(Arc::new)
    }
}
struct FamilyIds(Arc<Mutex<BTreeMap<String, u64>>>);
impl InternalIdGenerator for FamilyIds {
    fn generate_id(&self, entity: &str) -> Result<u64, RuntimeError> {
        let mut counters = self.0.lock().unwrap();
        let count = counters.entry(entity.into()).or_default();
        *count += 1;
        Ok(*count)
    }
    fn ensure_floor(&self, entity: &str, floor: u64) -> Result<(), RuntimeError> {
        let mut counters = self.0.lock().unwrap();
        let count = counters.entry(entity.into()).or_default();
        *count = (*count).max(floor);
        Ok(())
    }
}
#[derive(Clone, Debug, teaql_macros::TeaqlEntity)]
struct IdentityProbe {
    #[teaql(id)]
    id: u64,
    #[teaql(version)]
    version: i64,
    #[teaql(skip)]
    __load_state: teaql_core::eval::LoadState,
}
fn observe(input: &J) -> J {
    let models = descriptors(input);
    let leaf = models.last().unwrap();
    let mode = option(input, "mode", "");
    let mut output = json!({});
    match mode {
        "metadata" => {
            return json!({"leaf":describe(leaf),"storage":describe(&leaf.storage_descriptor())});
        }
        "policies" => {
            let policies = [
                "id",
                "name",
                "fee",
                "password",
                "campus",
                "specialty",
                "missing",
            ]
            .into_iter()
            .map(|field| {
                (
                    field,
                    format!("{:?}", SqlIntentRedactions::field_policy(leaf, field)),
                )
            })
            .collect::<BTreeMap<_, _>>();
            return json!({"policies": policies});
        }
        "physical" => {
            let mut inputs = vec![leaf];
            let mut conflicting = models[0].clone();
            if flag(input, "conflict", false) {
                conflicting.table_name = "conflicting_root".into();
                inputs.push(&conflicting);
            }
            return match teaql_sql::physical_entity_descriptors(&inputs) {
                Ok(values) => json!({"entities":values.iter().map(describe).collect::<Vec<_>>()}),
                Err(error) => json!({"error":error.to_string()}),
            };
        }
        "columns" => {
            return match teaql_sql::validate_inherited_storage_columns(
                leaf,
                [mapped(input, input["column"].as_str().unwrap())],
            ) {
                Ok(()) => json!({"entities":[]}),
                Err(error) => json!({"error":error.to_string()}),
            };
        }
        _ => {}
    }
    let form = option(input, "form", "all");
    let index = if form == "parent" {
        0
    } else if form == "middle" {
        models.len() / 2
    } else {
        models.len() - 1
    };
    let selected = query(&models[index], &models[0], form);
    if ["compile", "read"].contains(&mode) {
        match SqliteDialect.compile_select(&models[index], &selected) {
            Ok(compiled) => {
                output["sql"] = json!(compiled.sql);
                output["params"] = json!(
                    compiled
                        .params
                        .iter()
                        .map(|v| format!("{v:?}"))
                        .collect::<Vec<_>>()
                );
                output["policies"] = json!(
                    compiled
                        .log_context
                        .parameter_policies
                        .iter()
                        .map(|v| format!("{v:?}"))
                        .collect::<Vec<_>>()
                );
            }
            Err(error) => return json!({"error":error.to_string()}),
        }
        if mode == "compile" {
            return output;
        }
    }
    let provider =
        SqliteMutationExecutor::from_connection(rusqlite::Connection::open_in_memory().unwrap());
    provider.table_exists("absent_joined_fixture").unwrap();
    let mut metadata = InMemoryMetadataStore::new();
    for (index, entity) in models.iter().enumerate() {
        if !flag(input, "leaf_only", false) || index + 1 == models.len() {
            metadata = metadata.with_entity(entity.clone());
        }
    }
    let logger = RuntimeLogger::new(RuntimeLoggingOptions {
        environment: Some(BTreeMap::from([(
            "TEAQL_LOG_ENDPOINT".into(),
            "inheritance_bootstrap.log".into(),
        )])),
        ..Default::default()
    })
    .unwrap();
    let mut user_context = UserContext::new_with_logger(Arc::new(logger)).with_metadata(metadata);
    user_context.use_sqlite_provider(provider.clone());
    if mode == "ids" {
        let counters = Arc::new(Mutex::new(BTreeMap::new()));
        user_context = user_context.with_internal_id_generator(FamilyIds(counters.clone()));
        let mut ids = vec![];
        for entity in [&leaf.name, "School", &leaf.name, "Unrelated"] {
            ids.push(user_context.next_id(entity).unwrap());
        }
        let mut entity = IdentityProbe {
            id: 1001,
            version: 0,
            __load_state: teaql_core::eval::LoadState::NotLoaded,
        };
        user_context
            .initialize_generated_bootstrap_entity(&mut entity, &leaf.name, 1001)
            .unwrap();
        ids.push(user_context.next_id(&leaf.name).unwrap());
        return json!({"ids":ids,"spaces":counters.lock().unwrap().keys().cloned().collect::<Vec<_>>(),"new":entity.is_new()});
    }
    if mode == "ensure" && flag(input, "legacy", false) {
        let sql = format!(
            "CREATE TABLE {} ({})",
            SqliteDialect.quote_ident(&leaf.table_name),
            leaf.properties
                .iter()
                .map(|p| SqliteDialect.column_definition_sql(p).unwrap())
                .collect::<Vec<_>>()
                .join(", ")
        );
        provider
            .connection()
            .lock()
            .unwrap()
            .execute_batch(&sql)
            .unwrap();
    }
    for _ in 0..if mode == "ensure" { 2 } else { 1 } {
        if let Err(error) = futures_executor::block_on(user_context.ensure_schema()) {
            output["error"] = json!(error.to_string());
        }
    }
    if mode == "ensure" {
        let connection = provider.connection();
        let connection = connection.lock().unwrap();
        let rows = connection
            .prepare("SELECT name, sql FROM sqlite_master WHERE type='table' ORDER BY name")
            .unwrap()
            .query_map([], |r| {
                Ok(BTreeMap::from([
                    (
                        "name".to_owned(),
                        format!("{:?}", teaql_core::Value::Text(r.get::<_, String>(0)?)),
                    ),
                    (
                        "sql".to_owned(),
                        format!("{:?}", teaql_core::Value::Text(r.get::<_, String>(1)?)),
                    ),
                ]))
            })
            .unwrap()
            .collect::<Result<Vec<_>, _>>()
            .unwrap();
        output["schema"] = json!(rows);
        output["autocommit"] = json!(connection.is_autocommit());
        return output;
    }
    if output.get("error").is_some() {
        return output;
    }
    for (index, entity) in models.iter().enumerate() {
        let physical = entity.storage_descriptor();
        let fields = physical
            .properties
            .iter()
            .map(|p| SqliteDialect.quote_ident(&p.column_name))
            .collect::<Vec<_>>()
            .join(", ");
        let tuples = (index + 1..=models.len())
            .map(|id| {
                format!(
                    "({})",
                    physical
                        .properties
                        .iter()
                        .map(|p| if p.is_id {
                            id.to_string()
                        } else if p.is_version {
                            "1".into()
                        } else if p.name == "fee" {
                            if id % 2 == 1 {
                                "'3.50'".into()
                            } else {
                                "'-1.25'".into()
                            }
                        } else if p.name == "password" {
                            "NULL".into()
                        } else {
                            "'value'".into()
                        })
                        .collect::<Vec<String>>()
                        .join(", ")
                )
            })
            .collect::<Vec<_>>()
            .join(", ");
        provider
            .connection()
            .lock()
            .unwrap()
            .execute_batch(&format!(
                "INSERT INTO {} ({fields}) VALUES {tuples}",
                SqliteDialect.quote_ident(&physical.table_name)
            ))
            .unwrap();
    }
    let executor = SqlDataServiceExecutor::new(SqliteDialect, provider, Schema(models.clone()));
    let request = QueryRequest {
        query: selected,
        trace_chain: vec![],
        intent: QueryIntent::new(
            "Read joined inheritance",
            "Verify declaring storage and shared identity",
        )
        .unwrap(),
        capture_debug_query: false,
        capture_execution_metadata: false,
    };
    if ["stream", "early"].contains(&form) {
        futures_executor::block_on(async {
            let mut source = executor.query_stream(request, 1);
            let mut chunks = vec![];
            let mut all = vec![];
            while let Some(next) = source.next().await {
                match next {
                    Ok(chunk) => {
                        chunks.push(chunk.rows.len());
                        all.extend(chunk.rows);
                    }
                    Err(error) => {
                        output["error"] = json!(error.to_string());
                        break;
                    }
                }
                if form == "early" {
                    break;
                }
            }
            output["rows"] = rows(all);
            output["chunks"] = json!(chunks);
        });
    } else {
        match futures_executor::block_on(executor.query(request)) {
            Ok(result) => output["rows"] = rows(result.rows),
            Err(error) => output["error"] = json!(error.to_string()),
        }
    }
    output
}
fn main() {
    let bootstrap = std::path::Path::new("inheritance_bootstrap.log");
    assert!(
        !bootstrap.exists(),
        "The joined observer needs an empty owned directory"
    );
    for line in io::stdin().lock().lines() {
        let case: J = serde_json::from_str(&line.unwrap()).unwrap();
        println!(
            "{}",
            json!({"name":case["name"],"output":observe(&case["input"])})
        );
    }
    if bootstrap.exists() {
        std::fs::remove_file(bootstrap).unwrap();
    }
}
