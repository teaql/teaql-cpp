//! Public API oracle fixture adapted from locked Rust 8.2.0 entity_json/tests.rs.
//! The reference crates are used unmodified; see migration_targets.lock.json.
use teaql_runtime::{RuntimeModule, UserContext, JsonFieldNamingProfile};
use teaql_runtime::entity_json::{Definition, Field, Kind, Model, Error};
use std::collections::BTreeMap;
use teaql_core::{Entity, Value, eval::LoadState, time::Timestamp};

#[expect(
    clippy::duplicated_attributes,
    reason = "Independent one/many reverse relations intentionally share target and key metadata"
)]
#[teaql_macros::teaql_entity]
#[derive(Clone, Debug, teaql_macros::TeaqlEntity)]
#[teaql(entity = "WireRoot", indexed_layout)]
#[teaql(reverse_relation(
    name = "single_probe",
    target = "WireProbe",
    local_key = "id",
    foreign_key = "root_record_id",
    json_type = "Probe"
))]
#[teaql(reverse_relation(
    name = "probe_list",
    target = "WireProbe",
    local_key = "id",
    foreign_key = "root_record_id",
    many,
    json_type = "Probe"
))]
struct Root {
    #[teaql(id)]
    id: u64,
    #[teaql(version)]
    version: i64,
    display_name: Option<String>,
    #[teaql(skip)]
    __load_state: LoadState,
}
impl Root {
    const __TEAQL_FIELD_LAYOUT_REVISION: &'static str = "wire-root-v1";
    const __TEAQL_FIXED_FIELD_INDEXES: &'static [(&'static str, usize)] =
        &[("id", 0), ("version", 1), ("display_name", 2)];
    const __TEAQL_FIXED_FIELD_MAPPINGS: &'static [(&'static str, &'static str, &'static str)] = &[
        ("id", "id", "id"),
        ("version", "version", "version"),
        ("display_name", "display_name", "display_name"),
    ];
}
#[teaql_macros::teaql_entity]
#[derive(Clone, Debug, teaql_macros::TeaqlEntity)]
#[teaql(entity = "WireProbe", indexed_layout)]
struct Probe {
    #[teaql(id)]
    id: u64,
    #[teaql(version)]
    version: i64,
    reference_code: Option<String>,
    #[teaql(integer32)]
    count: i64,
    long_value: i64,
    amount: teaql_core::Decimal,
    flag: bool,
    ratio: f64,
    weight: f32,
    day: chrono::NaiveDate,
    clock: String,
    at: Timestamp,
    raw: serde_json::Value,
    #[teaql(column = "root_record")]
    root_record_id: Option<u64>,
    #[teaql(relation(target = "WireRoot", local_key = "root_record_id", foreign_key = "id"))]
    root_record: Option<Box<Root>>,
    #[teaql(dynamic)]
    properties: BTreeMap<String, Value>,
    #[teaql(skip)]
    __load_state: LoadState,
}
impl Probe {
    const __TEAQL_FIELD_LAYOUT_REVISION: &'static str = "wire-probe-v1";
    const __TEAQL_FIXED_FIELD_INDEXES: &'static [(&'static str, usize)] = &[
        ("id", 0),
        ("version", 1),
        ("reference_code", 2),
        ("count", 3),
        ("long_value", 4),
        ("amount", 5),
        ("flag", 6),
        ("ratio", 7),
        ("weight", 8),
        ("day", 9),
        ("clock", 10),
        ("at", 11),
        ("raw", 12),
        ("root_record", 13),
    ];
    const __TEAQL_FIXED_FIELD_MAPPINGS: &'static [(&'static str, &'static str, &'static str)] = &[
        ("id", "id", "id"),
        ("version", "version", "version"),
        ("reference_code", "reference_code", "reference_code"),
        ("count", "count", "count"),
        ("long_value", "long_value", "long_value"),
        ("amount", "amount", "amount"),
        ("flag", "flag", "flag"),
        ("ratio", "ratio", "ratio"),
        ("weight", "weight", "weight"),
        ("day", "day", "day"),
        ("clock", "clock", "clock"),
        ("at", "at", "at"),
        ("raw", "raw", "raw"),
        ("root_record", "root_record_id", "root_record"),
    ];
}
fn model() -> Model {
    Model::new(vec![
        Definition::new(
            "WireRoot",
            vec![
                Field::new("id", "id", Kind::Id),
                Field::new("version", "version", Kind::Version),
                Field::new("display_name", "display_name", Kind::Text).nullable(true),
                Field::new(
                    "single_probe",
                    "single_probe",
                    Kind::One {
                        target: "WireProbe".into(),
                    },
                )
                .nullable(true),
                Field::new(
                    "probe_list",
                    "probe_list",
                    Kind::Many {
                        target: "WireProbe".into(),
                    },
                ),
            ],
        ),
        Definition::new(
            "WireProbe",
            vec![
                Field::new("id", "id", Kind::Id),
                Field::new("version", "version", Kind::Version),
                Field::new("reference_code", "reference_code", Kind::Text).nullable(true),
                Field::new("count", "count", Kind::Integer),
                Field::new("long_value", "long_value", Kind::Long),
                Field::new("amount", "amount", Kind::Decimal),
                Field::new("flag", "flag", Kind::Boolean),
                Field::new("ratio", "ratio", Kind::Double),
                Field::new("weight", "weight", Kind::Float),
                Field::new("day", "day", Kind::Date),
                Field::new("clock", "clock", Kind::Time),
                Field::new("at", "at", Kind::DateTime),
                Field::new("raw", "raw", Kind::Json),
                Field::new(
                    "root_record",
                    "root_record_id",
                    Kind::Reference {
                        target: "WireRoot".into(),
                        detail_key: "root_record".into(),
                    },
                )
                .nullable(true),
            ],
        ),
    ])
    .unwrap()
}
fn context() -> UserContext {
    RuntimeModule::new()
        .entity::<Root>()
        .entity::<Probe>()
        .entity_json_model(model())
        .into_context()
}

fn round_trip<T: Entity>(model: &Model, context: &UserContext, payload: &str,
                        profile: JsonFieldNamingProfile) -> Result<serde_json::Value, Error> {
    let value = model.deserialize::<T>(context, payload, profile)?;
    let encoded = model.serialize(&value, profile)?;
    Ok(serde_json::from_str(&encoded).expect("wire encoder emits valid JSON"))
}
fn main() {
    use std::io::{self, BufRead};
    for line in io::stdin().lock().lines() {
        let line = line.expect("oracle input line");
        let input: serde_json::Value = serde_json::from_str(&line).expect("oracle envelope");
        let profile = match input["profile"].as_str().expect("profile") {
            "camel" => JsonFieldNamingProfile::CamelCase,
            "snake" => JsonFieldNamingProfile::SnakeCase,
            "pascal" => JsonFieldNamingProfile::PascalCase,
            _ => panic!("invalid oracle profile"),
        };
        let payload = input["payload"].as_str().expect("payload");
        let context = context();
        let model = model();
        let result = match input["entity"].as_str().expect("entity") {
            "WireRoot" => round_trip::<Root>(&model, &context, payload, profile),
            "WireProbe" => round_trip::<Probe>(&model, &context, payload, profile),
            _ => panic!("invalid oracle entity"),
        };
        let output = match result {
            Ok(value) => serde_json::json!({"ok":true, "value":value}),
            Err(error) => serde_json::json!({"ok":false, "error":error.to_wire()}),
        };
        println!("{}", output);
    }
}
