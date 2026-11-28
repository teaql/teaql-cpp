// Composed with the unchanged read observer's model fixture in an owned example.
use teaql_core::{DeleteCommand, InsertCommand, RecoverCommand, UpdateCommand, Value};
use teaql_data_service::{
    ExecutionMetadata, GuardedMutationExecutor, GuardedMutationRequest, MutationCommand,
    MutationExecutor, MutationRequest, MutationResult, Transaction, TransactionExecutor,
};

const WRITE_REASON: &str = "Persist root_private / child_private / credential_private";

fn write_values(values: &BTreeMap<String, Value>) -> J {
    json!(
        values
            .iter()
            .map(|(key, value)| (key.clone(), format!("{value:?}")))
            .collect::<BTreeMap<_, _>>()
    )
}

fn write_metadata(value: &ExecutionMetadata) -> J {
    let mut secrets = vec![];
    let mut forced = vec![];
    value
        .sql_log
        .intent_redactions
        .extend_secrets(false, &mut secrets);
    value
        .sql_log
        .intent_redactions
        .extend_secrets(true, &mut forced);
    json!({"operation":format!("{:?}",value.operation),"sql":value.parameterized_query,
        "params":value.params.iter().map(|v|format!("{v:?}")).collect::<Vec<_>>(),
        "policies":value.sql_log.parameter_policies.iter().map(|p|format!("{p:?}")).collect::<Vec<_>>(),
        "affected":value.affected_rows,"count":value.result_count,"comment":value.comment,
        "trace":value.trace_chain.iter().map(|n|json!({"kind":format!("{:?}",n.kind),"entity":n.entity_type,"id":n.entity_id,"comment":n.comment})).collect::<Vec<_>>(),
        "outcome":value.sql_log.execution_outcome.map(|v|v.as_str()),"secrets":secrets,"forced_secrets":forced,
        "statements":value.statements.iter().map(write_metadata).collect::<Vec<_>>()})
}

fn write_result(value: &MutationResult) -> J {
    json!({"affected":value.affected_rows,"generated":write_values(&value.generated_values),
        "snapshot":value.persisted_snapshot.as_ref().map(|v|write_values(v)),"metadata":write_metadata(&value.metadata)})
}

fn write_raw(sql: String) -> teaql_sql::CompiledQuery {
    teaql_sql::CompiledQuery {
        sql,
        params: vec![],
        comment: None,
        log_context: Default::default(),
    }
}

fn write_snapshot(provider: &SqliteMutationExecutor, models: &[D]) -> J {
    json!(
        models
            .iter()
            .map(|entity| {
                let id = entity.id_property().unwrap();
                let sql = format!(
                    "SELECT * FROM {} ORDER BY {}",
                    SqliteDialect.quote_ident(&entity.table_name),
                    SqliteDialect.quote_ident(&id.column_name)
                );
                (
                    entity.name.clone(),
                    rows(provider.fetch_all_compact(&write_raw(sql)).unwrap()),
                )
            })
            .collect::<BTreeMap<_, _>>()
    )
}

fn write_seed(provider: &SqliteMutationExecutor, models: &[D]) {
    for (index, entity) in models.iter().enumerate() {
        let storage = entity.storage_descriptor();
        let fields = storage
            .properties
            .iter()
            .map(|p| SqliteDialect.quote_ident(&p.column_name))
            .collect::<Vec<_>>()
            .join(", ");
        let tuples = (index + 1..=models.len())
            .map(|id| {
                format!(
                    "({})",
                    storage
                        .properties
                        .iter()
                        .map(|p| {
                            if p.is_id {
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
                            }
                        })
                        .collect::<Vec<String>>()
                        .join(", ")
                )
            })
            .collect::<Vec<_>>()
            .join(", ");
        provider
            .execute(&write_raw(format!(
                "INSERT INTO {} ({fields}) VALUES {tuples}",
                SqliteDialect.quote_ident(&storage.table_name)
            )))
            .unwrap();
    }
}

fn write_request(input: &J, models: &[D]) -> MutationRequest {
    let form = input["form"].as_str().unwrap();
    let leaf = models.last().unwrap();
    let id = if form == "missing_row" {
        999
    } else {
        models.len() as i64
    };
    let command = if ["insert", "duplicate_insert", "rollback_insert"].contains(&form) {
        let mut insert = InsertCommand::new(&leaf.name)
            .value("id", id)
            .value("version", 1_i64)
            .value("name", "root_private")
            .value("password", "credential_private")
            .value("fee", Value::Decimal("3.50".parse().unwrap()));
        for index in 1..models.len() {
            insert = insert.value(own_field(index), "child_private");
        }
        MutationCommand::Insert(insert)
    } else if form.starts_with("recover") || form == "guard_recover" {
        let mut recover = RecoverCommand::new(&leaf.name, id, -1);
        recover = match form {
            "recover_id" => recover.value("id", 17_i64),
            "recover_version" => recover.value("version", 17_i64),
            "recover_unknown" => recover.value("missing", "child_private"),
            _ => recover
                .value("name", "root_private")
                .value(own_field(models.len() - 1), "child_private")
                .value("password", "credential_private"),
        };
        MutationCommand::Recover(recover)
    } else if [
        "delete_soft",
        "delete_hard",
        "stale_delete",
        "guard_hard_deny",
        "guard_hard_allow",
    ]
    .contains(&form)
    {
        let mut deletion = DeleteCommand::new(&leaf.name, id)
            .expected_version(if form == "stale_delete" { 99 } else { 1 });
        if form != "delete_soft" {
            deletion = deletion.hard_delete();
        }
        MutationCommand::Delete(deletion)
    } else {
        let mut update = UpdateCommand::new(&leaf.name, id);
        if form != "missing_version" {
            update = update.expected_version(if form == "stale_update" { 99 } else { 1 });
        }
        update = match form {
            "update_root" => update.value("name", "root_private"),
            "update_middle" => update.value(own_field(1), "child_private"),
            "update_leaf" => update.value(own_field(models.len() - 1), "child_private"),
            "guard_changed" => update.value("campus", "SOUTH"),
            _ => {
                update = update
                    .value("name", "root_private")
                    .value("password", "credential_private")
                    .value("fee", Value::Decimal("10.25".parse().unwrap()));
                for index in 1..models.len() {
                    update = update.value(own_field(index), "child_private");
                }
                update
            }
        };
        MutationCommand::Update(update)
    };
    let request = MutationRequest::new(command, WRITE_REASON).unwrap();
    if form == "unowned_batch" {
        let first = MutationRequest::new(
            MutationCommand::Insert(
                InsertCommand::new("School")
                    .value("id", 999_i64)
                    .value("version", 1_i64)
                    .value("name", "first sibling"),
            ),
            "Write ordinary first sibling",
        )
        .unwrap();
        MutationRequest::new(MutationCommand::Batch(vec![first, request]), WRITE_REASON).unwrap()
    } else {
        request
    }
}

fn write_guard(input: &J, models: &[D]) -> Option<Expr> {
    match input["form"].as_str().unwrap() {
        "guard_deny" | "guard_hard_deny" => Some(Expr::eq("campus", "forbidden")),
        "guard_changed" | "guard_hard_allow" => Some(Expr::eq("campus", "value")),
        "guard_allow" | "guard_recover" | "unowned_guard" => {
            Some(Expr::eq("id", models.len() as i64))
        }
        _ => None,
    }
}

async fn observe_write(input: &J) -> J {
    let models = descriptors(input);
    let form = input["form"].as_str().unwrap();
    let provider =
        SqliteMutationExecutor::from_connection(rusqlite::Connection::open_in_memory().unwrap());
    provider
        .table_exists("absent_joined_write_fixture")
        .unwrap();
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
    user_context.ensure_schema().await.unwrap();
    if !["insert", "rollback_insert"].contains(&form) {
        write_seed(&provider, &models);
    }
    let root = &models[0];
    if form.starts_with("recover") || form == "guard_recover" {
        provider
            .execute(&write_raw(format!(
                "UPDATE {} SET {}=-1 WHERE {}={}",
                SqliteDialect.quote_ident(&root.table_name),
                SqliteDialect.quote_ident(&root.version_property().unwrap().column_name),
                SqliteDialect.quote_ident(&root.id_property().unwrap().column_name),
                models.len()
            )))
            .unwrap();
    }
    if form == "missing_child" {
        let leaf = models.last().unwrap();
        provider
            .execute(&write_raw(format!(
                "DELETE FROM {} WHERE {}={}",
                SqliteDialect.quote_ident(&leaf.table_name),
                SqliteDialect.quote_ident(&leaf.id_property().unwrap().column_name),
                models.len()
            )))
            .unwrap();
    }
    let before = write_snapshot(&provider, &models);
    let executor =
        SqlDataServiceExecutor::new(SqliteDialect, provider.clone(), Schema(models.clone()));
    let mut attempts = vec![];
    for attempt in 0..if form == "retry_update" { 2 } else { 1 } {
        let events = Arc::new(Mutex::new(Vec::<ExecutionMetadata>::new()));
        let target = events.clone();
        let observer: teaql_data_service::ExecutionObserver<'static> =
            Arc::new(move |value| target.lock().unwrap().push(value));
        let request = write_request(input, &models);
        let guard = write_guard(input, &models);
        let unowned = form.starts_with("unowned");
        let commit = form != "rollback_insert" && (form != "retry_update" || attempt == 1);
        let (result, committed) = if unowned {
            let result = if let Some(guard) = guard {
                executor
                    .mutate_guarded_observed(
                        GuardedMutationRequest::new(request, guard),
                        Some(observer),
                    )
                    .await
            } else {
                executor.mutate_observed(request, Some(observer)).await
            };
            (result, false)
        } else {
            let transaction = executor.begin().await.unwrap();
            let result = if let Some(guard) = guard {
                transaction
                    .mutate_guarded_observed(
                        GuardedMutationRequest::new(request, guard),
                        Some(observer),
                    )
                    .await
            } else {
                transaction.mutate_observed(request, Some(observer)).await
            };
            let committed = result.is_ok() && commit;
            if committed {
                transaction.commit().await.unwrap();
            } else {
                transaction.rollback().await.unwrap();
            }
            (result, committed)
        };
        let result = match result {
            Ok(value) => write_result(&value),
            Err(error) => json!({"error":error.to_string()}),
        };
        attempts.push(json!({"result":result,"events":events.lock().unwrap().iter().map(write_metadata).collect::<Vec<_>>(),"committed":committed,"after":write_snapshot(&provider,&models)}));
    }
    let autocommit = provider.connection().lock().unwrap().is_autocommit();
    json!({"before":before,"attempts":attempts,"autocommit":autocommit})
}

fn main() {
    let bootstrap = std::path::Path::new("inheritance_bootstrap.log");
    if bootstrap.exists() {
        panic!("The joined write observer requires an empty owned directory");
    }
    for line in io::stdin().lock().lines() {
        let case: J = serde_json::from_str(&line.unwrap()).unwrap();
        let output = futures_executor::block_on(observe_write(&case["input"]));
        println!("{}", json!({"name":case["name"],"output":output}));
    }
    if bootstrap.exists() {
        std::fs::remove_file(bootstrap).unwrap();
    }
}
