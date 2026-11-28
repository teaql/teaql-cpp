use inheritance_matching_service_core::teaql_core::{Entity, Value};
use inheritance_matching_service_core::{Q, service_runtime_from_pool};
use rusqlite::{Connection, types::ValueRef};
use serde_json::{Value as J, json};
use std::io::{self, BufRead};
use std::sync::{Arc, Mutex};
use teaql_runtime::{
    AuditedSaveExt, CheckObjectStatus, CheckResult, CheckResults, Checker, CheckerRegistry,
    EntityValues, LedgerEntity, MutationDecision, MutationPlan, MutationPolicy,
    MutationPolicyIdentity, MutationPolicyRegistry, ObjectLocation, RuntimeError, SafeAuditEvent,
    SafeAuditEventSink, UserContext,
};

fn record_intent(value: J) {
    if let Ok(path) = std::env::var("TEAQL_OWNED_GRAPH_INTENT_REPORT") {
        use std::io::Write as _;
        let mut output = std::fs::OpenOptions::new()
            .create(true)
            .append(true)
            .open(path)
            .unwrap();
        writeln!(output, "{value}").unwrap();
    }
}

#[derive(Default)]
struct Evidence {
    plans: Vec<MutationPlan>,
    audits: Vec<SafeAuditEvent>,
    checkers: Vec<String>,
    deny: bool,
}

struct Policy(Arc<Mutex<Evidence>>);
impl MutationPolicy for Policy {
    fn identity(&self) -> MutationPolicyIdentity {
        MutationPolicyIdentity::new("inheritance_policy", "1", "local")
    }
    fn review(&self, _: &UserContext, plan: &MutationPlan) -> MutationDecision {
        let mut evidence = self.0.lock().unwrap();
        evidence.plans.push(plan.clone());
        if evidence.deny {
            MutationDecision::deny(
                "INHERITED_SAVE_DENIED",
                "Inherited Save denied",
                Vec::<String>::new(),
            )
        } else {
            MutationDecision::allow()
        }
    }
}
struct Registry(Arc<Policy>);
impl MutationPolicyRegistry for Registry {
    fn resolve(&self, _: &str) -> Option<Arc<dyn MutationPolicy>> {
        Some(self.0.clone())
    }
}

struct Sink {
    evidence: Arc<Mutex<Evidence>>,
    pool: Arc<Mutex<Connection>>,
}
impl SafeAuditEventSink for Sink {
    fn on_safe_event(&self, _: &UserContext, event: &SafeAuditEvent) -> Result<(), RuntimeError> {
        if !self.pool.lock().unwrap().is_autocommit() {
            return Err(RuntimeError::Event(
                "Business audit preceded SQLite commit".into(),
            ));
        }
        self.evidence.lock().unwrap().audits.push(event.clone());
        Ok(())
    }
}

struct RecordingChecker {
    inner: Arc<dyn Checker>,
    evidence: Arc<Mutex<Evidence>>,
}
impl Checker for RecordingChecker {
    fn entity(&self) -> &str {
        self.inner.entity()
    }
    fn check_and_fix(
        &self,
        context: &UserContext,
        values: &mut EntityValues,
        location: &ObjectLocation,
        results: &mut CheckResults,
    ) {
        self.inner.check_and_fix(context, values, location, results);
    }
    fn check_and_fix_for_mutation(
        &self,
        context: &UserContext,
        values: &mut EntityValues,
        location: &ObjectLocation,
        results: &mut CheckResults,
        effective: bool,
    ) {
        let entry_status = CheckObjectStatus::from_values(values);
        self.inner
            .check_and_fix_for_mutation(context, values, location, results, effective);
        if values
            .get("version")
            .and_then(Value::try_i64)
            .is_some_and(|version| version < 0)
        {
            record_intent(
                json!({"checker":self.entity(),"effective":effective,"status_before":format!("{:?}",entry_status),
                "status_after":format!("{:?}",CheckObjectStatus::from_values(values)),"values":format!("{:?}",values)}),
            );
        }
        if !effective && CheckObjectStatus::from_values(values) != CheckObjectStatus::Create {
            return;
        }
        self.evidence
            .lock()
            .unwrap()
            .checkers
            .push(self.entity().to_owned());
        if values.get("name").and_then(Value::try_text) == Some("FIX") {
            values.insert("name".into(), Value::from("Fixed inherited name"));
        }
        if values.get("name").and_then(Value::try_text) == Some("REJECT") {
            results.push(CheckResult::required(location.clone().member("name")));
        }
    }
}
struct Checkers(teaql_runtime::InMemoryCheckerRegistry, Arc<Mutex<Evidence>>);
impl CheckerRegistry for Checkers {
    fn checker(&self, entity: &str) -> Option<Arc<dyn Checker>> {
        self.0.checker(entity).map(|inner| {
            Arc::new(RecordingChecker {
                inner,
                evidence: self.1.clone(),
            }) as Arc<dyn Checker>
        })
    }
}

struct Fixture {
    context: UserContext,
    pool: Arc<Mutex<Connection>>,
    evidence: Arc<Mutex<Evidence>>,
}
impl Fixture {
    async fn new() -> Result<Self, Box<dyn std::error::Error>> {
        let pool = Arc::new(Mutex::new(Connection::open_in_memory()?));
        let mut context = service_runtime_from_pool(pool.clone()).await?;
        context.ensure_schema().await?;
        let evidence = Arc::new(Mutex::new(Evidence::default()));
        context.set_checker_registry(Checkers(
            inheritance_matching_service_core::checker_registry(),
            evidence.clone(),
        ));
        context.set_mutation_policy_registry(Registry(Arc::new(Policy(evidence.clone()))));
        context.set_mutation_policy_approval_provider(|identity: &MutationPolicyIdentity| {
            if identity.id != "inheritance_policy"
                || identity.version != "1"
                || identity.fingerprint != "local"
            {
                return None;
            }
            Some(teaql_runtime::MutationPolicyApproval::new(
                identity.clone(),
                "shared_fixture",
                std::time::UNIX_EPOCH,
            ))
        });
        context.set_custom_event_sink(Sink {
            evidence: evidence.clone(),
            pool: pool.clone(),
        });
        Ok(Self {
            context,
            pool,
            evidence,
        })
    }
    fn clear(&self) {
        let mut value = self.evidence.lock().unwrap();
        value.plans.clear();
        value.audits.clear();
        value.checkers.clear();
    }
    fn deny(&self, value: bool) {
        self.evidence.lock().unwrap().deny = value;
    }
    fn rows(&self, id: u64) -> J {
        let connection = self.pool.lock().unwrap();
        let mut output = serde_json::Map::new();
        for (entity, sql) in [
            (
                "Platform",
                "SELECT id,version,name FROM platform_data WHERE id=?",
            ),
            (
                "School",
                "SELECT id,version,name,platform AS platform_id FROM school_data WHERE id=?",
            ),
            (
                "Academy",
                "SELECT id,\"Legacy Campus Code\" AS campus_code FROM academy_data WHERE id=?",
            ),
            (
                "TrainingAcademy",
                "SELECT id,specialty FROM training_academy_data WHERE id=?",
            ),
        ] {
            let mut statement = connection.prepare(sql).unwrap();
            let names = statement
                .column_names()
                .map(|name| name.to_string())
                .collect::<Vec<_>>();
            let mut rows = statement
                .query([i64::try_from(if entity == "Platform" { 1_u64 } else { id }).unwrap()])
                .unwrap();
            let value = if let Some(row) = rows.next().unwrap() {
                let mut result = serde_json::Map::new();
                for (index, name) in names.into_iter().enumerate() {
                    let value = match row.get_ref(index).unwrap() {
                        ValueRef::Integer(value) => json!(value),
                        ValueRef::Text(value) => json!(std::str::from_utf8(value).unwrap()),
                        ValueRef::Null => J::Null,
                        _ => panic!("Unexpected storage value in shared graph observation"),
                    };
                    result.insert(name, value);
                }
                J::Object(result)
            } else {
                J::Null
            };
            assert!(rows.next().unwrap().is_none());
            output.insert(entity.to_owned(), value);
        }
        J::Object(output)
    }
    fn governance(&self) -> J {
        let evidence = self.evidence.lock().unwrap();
        let plans = evidence.plans.iter().map(|plan| json!({"root":plan.root_entity_type,
            "reason":plan.audit_reason,"operations":plan.operations.iter().map(|operation|
                json!({"entity":operation.entity.entity,"id":operation.entity.id.to_json_value(),
                    "original_version":operation.original_version,
                    "values":operation.changed_values.iter().filter(|(name,_)| projected_field(name))
                        .map(|(name,value)|(name.to_owned(),value.to_json_value())).collect::<serde_json::Map<_,_>>()})
            ).collect::<Vec<_>>() })).collect::<Vec<_>>();
        let audits = evidence.audits.iter().map(|event| json!({
            "kind":format!("{:?}",event.kind),"entity":event.entity,
            "id":event.entity_id,
            "fields":event.fields.iter().filter(|field| projected_field(&field.name)).map(|field| json!({
                "name":field.name,"value":field.value,"masked":field.masked,"truncated":field.truncated,
                "raw_length":field.raw_length,"output_length":field.output_length,
                "mask_reason":field.mask_reason,"truncate_reason":field.truncate_reason
            })).collect::<Vec<_>>(),
            "reasons":event.trace_chain.iter().filter(|node|node.kind == inheritance_matching_service_core::teaql_core::TraceKind::AuditReason)
                .map(|node|json!({"entity":node.entity_type,"comment":node.comment})).collect::<Vec<_>>()
        })).collect::<Vec<_>>();
        json!({"plans":plans,"audits":audits,"checkers":evidence.checkers})
    }
    async fn attempt<T: Entity + Clone + Send + 'static>(
        &self,
        output: &mut Vec<J>,
        step: &str,
        value: &T,
        id: u64,
    ) -> Result<T, RuntimeError> {
        self.clear();
        if step == "Recover without scalar edits" {
            record_intent(
                json!({"step":step,"snapshot":format!("{:?}",value.original_values()),
                "values":format!("{:?}",value.clone().into_values()),"dirty":format!("{:?}",value.dirty_fields())}),
            );
        }
        let result = AuditedSaveExt::save(value.clone().audit_as(step), &self.context).await;
        let (view, error) = match &result {
            Ok(saved) => {
                let fields = saved.clone().into_values();
                (
                    json!({"static":T::ENTITY_NAME,"runtime":saved.runtime_type(),
                    "id":fields.get("id").map(Value::to_json_value),"version":fields.get("version").map(Value::to_json_value),
                    "name":fields.get("name").map(Value::to_json_value)}),
                    J::Null,
                )
            }
            Err(error) => {
                let (kind, checks) = match error {
                    RuntimeError::Check(values) => ("Check", values.iter().map(|value|
                        json!({"rule":value.rule.wire_id(),"path":value.location.model_path()})).collect::<Vec<_>>()),
                    RuntimeError::Policy(_) => ("Policy",Vec::new()),
                    RuntimeError::Graph(_) => ("Graph",Vec::new()),
                    _ => ("Other",Vec::new()),
                };
                (
                    J::Null,
                    json!({"kind":kind,"checks":checks,"message":error.to_string()}),
                )
            }
        };
        output.push(
            json!({"step":step,"ok":result.is_ok(),"view":view,"error":error,
            "rows":self.rows(id),"governance":self.governance()}),
        );
        result
    }
}

fn projected_field(name: &str) -> bool {
    matches!(
        name,
        "id" | "version" | "name" | "campus_code" | "specialty" | "platform"
    )
}

macro_rules! load {
    ($fixture:expr,$entity:ident,$id:expr) => {
        Q::$entity()
            .with_id_is($id)
            .limit(1)
            .comment("Load a shared inherited view")
            .purpose("Compare authoritative graph state")
            .execute_for_one(&$fixture.context)
            .await?
            .ok_or("Requested shared view missing")?
    };
}

async fn observe(input: &J) -> Result<J, Box<dyn std::error::Error>> {
    let fixture = Fixture::new().await?;
    let mut output = Vec::new();
    let scenario = input["scenario"].as_str().ok_or("Scenario required")?;
    let name = input["name"].as_str().ok_or("Name required")?;
    if scenario == "deep" {
        let mut leaf = Q::training_academies()
            .comment("Create a deep shared view")
            .purpose("Compare governed inheritance across three tables")
            .new_entity(&fixture.context);
        leaf.update_name(name);
        leaf.update_platform_id(1_u64);
        leaf.update_school_type_to_primary();
        leaf.update_student_capacity(20_i64);
        leaf.update_campus_code("NORTH");
        leaf.update_specialty("Systems");
        let id = leaf.id();
        leaf = fixture
            .attempt(&mut output, "Create inherited object", &leaf, id)
            .await?;
        let mut parent = load!(fixture, schools, id);
        parent.update_name("Parent edit");
        let _ = fixture
            .attempt(&mut output, "Update parent view", &parent, id)
            .await?;
        leaf = load!(fixture, training_academies, id);
        leaf.update_name("Deep edit");
        leaf.update_campus_code("WEST");
        leaf.update_specialty("GPU");
        let _ = fixture
            .attempt(&mut output, "Update every declaring table", &leaf, id)
            .await?;
        return Ok(json!(output));
    }
    let mut child = Q::academies()
        .comment("Create a shared inherited view")
        .purpose("Compare governed graph Save through production owners")
        .new_entity(&fixture.context);
    child.update_name(name);
    child.update_platform_id(1_u64);
    child.update_school_type_to_primary();
    child.update_student_capacity(20_i64);
    child.update_campus_code("NORTH");
    let id = child.id();
    child = fixture
        .attempt(&mut output, "Create inherited object", &child, id)
        .await?;
    match scenario {
        "lifecycle" => {
            let mut stale = load!(fixture, academies, id);
            let mut parent = load!(fixture, schools, id);
            let _ = fixture
                .attempt(&mut output, "Save unchanged parent view", &parent, id)
                .await?;
            child.update_name("Child edit");
            child.update_campus_code("WEST");
            child = fixture
                .attempt(&mut output, "Update child view", &child, id)
                .await?;
            stale.update_name("Stale edit");
            let _ = fixture
                .attempt(&mut output, "Reject stale child", &stale, id)
                .await;
            let mut partial = Q::academies_minimal()
                .with_id_is(id)
                .select_name()
                .limit(1)
                .comment("Load a partial inherited view")
                .purpose("Reject incomplete write targets")
                .execute_for_one(&fixture.context)
                .await?
                .ok_or("partial view missing")?;
            partial.update_name("Partial edit");
            let _ = fixture
                .attempt(&mut output, "Reject partial child", &partial, id)
                .await;
            parent = load!(fixture, schools, id);
            parent.update_name("Parent edit");
            let _ = fixture
                .attempt(&mut output, "Update parent view", &parent, id)
                .await?;
            child = load!(fixture, academies, id);
            child.mark_for_deletion();
            let _ = fixture
                .attempt(&mut output, "Delete inherited object", &child, id)
                .await?;
            let mut tombstone = Q::academies()
                .deleted_rows_only()
                .with_id_is(id)
                .limit(1)
                .comment("Load the complete tombstone")
                .purpose("Compare inherited recovery")
                .execute_for_one(&fixture.context)
                .await?
                .ok_or("tombstone missing")?;
            let mut stale_tombstone = Q::academies()
                .deleted_rows_only()
                .with_id_is(id)
                .limit(1)
                .comment("Retain an independent tombstone")
                .purpose("Compare stale recovery rejection")
                .execute_for_one(&fixture.context)
                .await?
                .ok_or("stale tombstone missing")?;
            tombstone.mark_to_recover();
            tombstone = fixture
                .attempt(&mut output, "Recover without scalar edits", &tombstone, id)
                .await?;
            stale_tombstone.mark_to_recover();
            let _ = fixture
                .attempt(&mut output, "Reject stale recovery", &stale_tombstone, id)
                .await;
            tombstone.mark_for_deletion();
            let _ = fixture
                .attempt(&mut output, "Delete recovered object", &tombstone, id)
                .await?;
            tombstone = Q::academies()
                .deleted_rows_only()
                .with_id_is(id)
                .limit(1)
                .comment("Load the next tombstone")
                .purpose("Compare recovery corrections")
                .execute_for_one(&fixture.context)
                .await?
                .ok_or("next tombstone missing")?;
            tombstone.update_name("Recovered edit");
            tombstone.update_campus_code("EAST");
            tombstone.mark_to_recover();
            tombstone = fixture
                .attempt(&mut output, "Recover with scalar edits", &tombstone, id)
                .await?;
            tombstone.mark_to_recover();
            let _ = fixture
                .attempt(&mut output, "Reject live recovery", &tombstone, id)
                .await;
        }
        "governance" => {
            let mut parent = load!(fixture, schools, id);
            parent.update_name("FIX");
            parent = fixture
                .attempt(&mut output, "Repair parent business value", &parent, id)
                .await?;
            parent.update_name("Denied edit");
            fixture.deny(true);
            let _ = fixture
                .attempt(&mut output, "Reject denied parent plan", &parent, id)
                .await;
            fixture.deny(false);
            parent = fixture
                .attempt(&mut output, "Retry denied parent plan", &parent, id)
                .await?;
            parent.update_name("REJECT");
            let _ = fixture
                .attempt(&mut output, "Reject Checker finding", &parent, id)
                .await;
        }
        "partial_parent" => {
            let mut parent = Q::schools_minimal()
                .with_id_is(id)
                .select_name()
                .limit(1)
                .comment("Load a partial parent")
                .purpose("Reject incomplete parent write targets")
                .execute_for_one(&fixture.context)
                .await?
                .ok_or("partial parent missing")?;
            parent.update_name("Partial parent edit");
            let _ = fixture
                .attempt(&mut output, "Reject partial parent", &parent, id)
                .await;
        }
        "stale_parent" => {
            let mut parent = load!(fixture, schools, id);
            child.update_campus_code("WEST");
            let _ = fixture
                .attempt(&mut output, "Update child own field", &child, id)
                .await?;
            parent.update_name("Stale parent edit");
            let _ = fixture
                .attempt(&mut output, "Reject stale parent", &parent, id)
                .await;
        }
        "recovery_rejection" => {
            child.mark_for_deletion();
            let _ = fixture
                .attempt(&mut output, "Delete inherited object", &child, id)
                .await?;
            let mut partial = Q::academies_minimal()
                .deleted_rows_only()
                .with_id_is(id)
                .select_name()
                .limit(1)
                .comment("Load a partial tombstone")
                .purpose("Reject incomplete recovery targets")
                .execute_for_one(&fixture.context)
                .await?
                .ok_or("partial tombstone missing")?;
            partial.mark_to_recover();
            let _ = fixture
                .attempt(&mut output, "Reject partial recovery", &partial, id)
                .await;
            let mut deleted = Q::academies()
                .deleted_rows_only()
                .with_id_is(id)
                .limit(1)
                .comment("Load an inherited tombstone")
                .purpose("Recover complete persisted state")
                .execute_for_one(&fixture.context)
                .await?
                .ok_or("tombstone missing")?;
            deleted.mark_to_recover();
            deleted = fixture
                .attempt(&mut output, "Recover without scalar edits", &deleted, id)
                .await?;
            deleted.mark_to_recover();
            let _ = fixture
                .attempt(&mut output, "Reject live recovery", &deleted, id)
                .await;
        }
        "fix_denial_retry" => {
            let mut parent = load!(fixture, schools, id);
            parent.update_name("FIX");
            fixture.deny(true);
            let _ = fixture
                .attempt(&mut output, "Deny repaired parent plan", &parent, id)
                .await;
            fixture.deny(false);
            let _ = fixture
                .attempt(&mut output, "Retry repaired parent plan", &parent, id)
                .await?;
        }
        "rollback_retry" => {
            let mut root = Q::platforms()
                .with_id_is(1_u64)
                .select_school_list_with(Q::schools().with_id_is(id).limit(1))
                .limit(1)
                .comment("Load the shared graph")
                .purpose("Compare atomic multi-object Save")
                .execute_for_one(&fixture.context)
                .await?
                .ok_or("graph root missing")?;
            let mut participant = root
                .school_list()
                .value()
                .ok_or("school list not loaded")?
                .iter()
                .next()
                .ok_or("graph child missing")?
                .clone();
            root.update_name("Graph root");
            participant.update_name("ROLLBACK_REJECT");
            root.include_pending_mutations_from(&participant)?;
            fixture.pool.lock().unwrap().execute_batch("CREATE TRIGGER owned_shared_late_fault BEFORE UPDATE ON school_data WHEN NEW.name='ROLLBACK_REJECT' BEGIN SELECT CASE WHEN (SELECT name FROM platform_data LIMIT 1)='Graph root' THEN RAISE(ABORT,'owned shared late fault') ELSE RAISE(ABORT,'wrong shared fault order') END; END;")?;
            let _ = fixture
                .attempt(&mut output, "Roll back a late graph failure", &root, id)
                .await;
            participant.update_name("Retried child");
            root.include_pending_mutations_from(&participant)?;
            let _ = fixture
                .attempt(&mut output, "Retry the retained graph", &root, id)
                .await?;
        }
        _ => return Err("Unknown shared inherited graph scenario".into()),
    }
    Ok(json!(output))
}

#[tokio::main(flavor = "multi_thread", worker_threads = 2)]
async fn main() -> Result<(), Box<dyn std::error::Error>> {
    for line in io::stdin().lock().lines() {
        let input: J = serde_json::from_str(&line?)?;
        println!("{}", observe(&input).await?);
    }
    Ok(())
}
