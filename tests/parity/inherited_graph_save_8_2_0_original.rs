use inheritance_matching_service_core::teaql_core::Entity as _;
use inheritance_matching_service_core::{AuditedSave as _, Q, ServiceRuntimeConfig, service_runtime};
use serde_json::json;

#[tokio::main(flavor = "multi_thread", worker_threads = 2)]
async fn main() -> Result<(), Box<dyn std::error::Error>> {
    let context = service_runtime(ServiceRuntimeConfig::from_env()?).await?;
    context.ensure_schema().await?;
    let mut input = Q::training_academies()
        .comment("Create a deep inherited observer object")
        .purpose("Observe own-field-only graph Save through the original generated API")
        .new_entity(&context);
    input.update_name("Deep academy");
    input.update_platform_id(1_u64);
    input.update_school_type_to_primary();
    input.update_student_capacity(20_i64);
    input.update_campus_code("EAST");
    input.update_specialty("Systems");
    let created = input.audit_as("Create all declaring tables").save(&context).await?;
    let id = created.id();
    let mut middle = Q::academies().with_id_is(id).limit(1)
        .comment("Read the middle static view")
        .purpose("Observe an own-field-only inherited update")
        .execute_for_one(&context).await?.ok_or("middle missing")?;
    middle.update_campus_code("WEST");
    let middle = middle.audit_as("Edit only the middle declaring table").save(&context).await;
    let middle_result = match middle {
        Ok(value) => json!({"ok":true,"version":value.version()}),
        Err(error) => json!({"ok":false,"error":error.to_string()}),
    };
    let mut leaf = Q::training_academies().with_id_is(id).limit(1)
        .comment("Read the deep static view")
        .purpose("Observe an own-field-only leaf update")
        .execute_for_one(&context).await?.ok_or("leaf missing")?;
    leaf.update_specialty("GPU");
    let leaf = leaf.audit_as("Edit only the deepest declaring table").save(&context).await;
    let leaf_result = match leaf {
        Ok(value) => json!({"ok":true,"version":value.version()}),
        Err(error) => json!({"ok":false,"error":error.to_string()}),
    };
    println!("INHERITED_OWN_FIELD_OBSERVATION={}",json!({"created_version":created.version(),
        "middle":middle_result,"leaf":leaf_result}));
    Ok(())
}
