## Summary

Generated inherited sample initialization fails on a fresh SQLite database with the generated database-backed `DataServiceIdGenerator`. The first subtype receives ID 1 in an independent `academy` counter even though its inherited School row shares the already populated `school_data` primary-key namespace. Initialization stops with `UNIQUE constraint failed: school_data.id` after the 20 base School objects have committed.

The generated constructor passes the lower-case inherent `ENTITY_NAME` into `UserContext::next_id`; the runtime metadata lookup uses the class-style entity name. Lookup therefore misses before inheritance-root routing can select the shared School namespace. This is an identity-contract mismatch across generated constructors and runtime metadata, reported here because Context owns the family-ID routing contract.

## Executed versions and scope

- Rust runtime: **8.2.0**, [`ebbc6c3ef3f241e4f35f4db997944fe31853cc51`](https://github.com/teaql/teaql-rs/commit/ebbc6c3ef3f241e4f35f4db997944fe31853cc51).
- Generator: **4.3.0**, [`2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7`](https://github.com/teaql/teaql-code-gen/commit/2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7); Rust `rust-lib-core` output.
- Linux `x86_64-unknown-linux-gnu`; `rustc 1.97.1 (8bab26f4f 2026-07-14)`, Cargo `1.97.1 (c980f4866 2026-06-30)`, LLVM 22.1.6.
- In-memory SQLite through the generated data-service/provider wiring.
- The generated Rust SDK was not patched. Reference revisions and generated SDK source hashes were checked before and after execution.

This report concerns the executed **8.2.0** reference. It has **not** been rerun against 8.3.0 or current `main`.

## Trigger

Use the three-level inheritance model below: `School -> Academy -> ResearchAcademy`, with Platform as the Context root. Install the trusted generated module metadata and the generated SQLite data-service executor, then call `ensure_schema()` followed by `generate_sample_data(Tiny, seed=0)` once. No fault trigger or application mutation is needed.

The executed setup is:

```rust
let pool = Arc::new(Mutex::new(rusqlite::Connection::open_in_memory().unwrap()));
let mut user_context = domain::module().into_context();
let transport = domain::DataServiceMutationExecutor::new(pool.clone());
user_context.set_internal_id_generator(
    domain::DataServiceIdGenerator::from_executor(transport.clone()),
);
user_context.use_sqlite_provider(transport.clone());
let executor = domain::ServiceRuntimeExecutor::new(transport);
user_context.register_executor(executor.clone());
user_context.insert_resource(executor);
wait(user_context.ensure_schema()).unwrap();
let result = wait(domain::generate_sample_data(
    &user_context,
    domain::SampleDataPlan { scale: domain::SampleDataScale::Tiny, seed: 0 },
));
```

The metadata is installed by `module().into_context()`; this is not a missing-metadata setup. The failure is specifically demonstrated with the generated **database-backed per-entity ID generator**; it is not a claim about every configurable ID generator.

## Actual result

Exact excerpt from `inherited/000`:

```json
{
  "id": "inherited/000",
  "schema_error": null,
  "report": {
    "error": "graph write error: Transport error: UNIQUE constraint failed: school_data.id"
  },
  "physical_row_counts": {
    "school": 20,
    "academy": 0,
    "research": 0
  },
  "teaql_id_space": [
    {
      "current_level": 1,
      "type_name": "academy"
    },
    {
      "current_level": 1,
      "type_name": "platform"
    },
    {
      "current_level": 20,
      "type_name": "school"
    }
  ]
}
```

Schema/bootstrap succeeds. The first Academy attempts a School parent insert using an already committed School ID. Its transaction fails; ResearchAcademy initialization is never reached. Earlier successful School writes remain committed, so initialization is incomplete.

## Expected result

All members of one inheritance family must allocate IDs from their common root namespace before inserting their shared ancestor rows. For this positive Tiny case, all three logical types should finish: 20 School, 20 Academy and 20 ResearchAcademy objects, yielding these physical row counts:

| Physical table | Expected rows | Actual rows |
| --- | ---: | ---: |
| `school_data` | 60 | 20 |
| `academy_data` | 40 | 0 |
| `research_academy_data` | 20 | 0 |

The common `school` allocation reaches 60; `platform` remains 1. Independent counters must still be allowed for unrelated inheritance families.

## Source analysis at the locked commits

1. The generated [inherent entity constant](https://github.com/teaql/teaql-code-gen/blob/2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7/generator/src/main/resources/generator/rust-lib-core/entity/struct.rs.stg#L67) uses the model name, e.g. `Academy::ENTITY_NAME == "academy"`. The generated trait/metadata identity is class-style `Academy` (and correspondingly `School` / `ResearchAcademy`).
2. The generated [request constructor](https://github.com/teaql/teaql-code-gen/blob/2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7/generator/src/main/resources/generator/rust-lib-core/request/index.stg#L1586-L1597) calls `next_id(crate::Academy::ENTITY_NAME)`, selecting the inherent lower-case constant. The [sample-data template](https://github.com/teaql/teaql-code-gen/blob/2857e0b0bc6afbf88618a4b9e1ffa79c9d764bd7/generator/src/main/resources/generator/rust-lib-core/sample_data/index.stg#L244) uses that constructor.
3. [`UserContext::generate_id`](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-runtime/src/context.rs#L875-L896) first performs `self.entity(entity)` and only resolves `descriptor.inheritance_root()` if that exact lookup succeeds. [`InMemoryMetadataStore::entity`](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-runtime/src/registry.rs#L640-L663) uses the registered name directly. The lower-case input misses the class-style descriptor, and Context falls back to the supplied subtype name.
4. The downstream [ID-space canonicalization](https://github.com/teaql/teaql-rs/blob/ebbc6c3ef3f241e4f35f4db997944fe31853cc51/teaql-runtime/src/id.rs#L16-L32) normalizes spelling, but cannot recover the missing inheritance-family resolution. The separate `academy` and `school` rows in the observed ID-space table demonstrate the result.

Please align the generated identity and runtime metadata/family-resolution contract. Check floor reservation as well as allocation, so bootstrap/restart paths do not reserve a different namespace from creation.

## Isolation experiment and regression checks

A second run kept the generated Rust SDK unchanged and installed only a public `InternalIdGenerator` adapter. It mapped `academy`/`Academy` and `research_academy`/`ResearchAcademy` to `School` in **both** `generate_id` and `ensure_floor`, delegating every other identity unchanged. The affected positive case then completed with the expected physical rows. This isolates the failure to family-ID routing; it is a workaround, not evidence that the default configuration succeeds.

The original unadapted run covered 132 inputs and 206 sample calls: 139 inherited primary-key failures, six deliberate trigger failures and 61 successful reports. The separately configured adapter run covered the same 132 inputs/206 calls, including deliberate failure cases, without patching generated SDK source. Its complete observations also matched the independent C++ implementation. These counts describe the corpus, not 139 distinct bugs.

Suggested regression coverage:

- The three-level model and the positive Tiny/seed-0 case above complete using the generated database-backed ID provider.
- Generated constructors for the base and both subtypes share one family counter.
- Floor reservation, bootstrap and repeated sample rounds preserve the same family namespace.
- Unrelated model families retain independent allocation.
- Duplicate-key errors from deliberately bad application data are still reported.

Related: #327 concerns a different inherited-save symptom (missing parent visibility). This reproduction reaches a parent insert and fails because its generated ID collides with existing parent rows.

## Reproduction material

The model and observer below are the exact sources used in the executed run. The small `cases.json` selects the affected input(s) from that run's larger corpus. This report packages existing executed evidence; the reduced standalone Cargo layout below has not been separately rebuilt.

1. Check out `teaql/teaql-rs` at `ebbc6c3ef3f241e4f35f4db997944fe31853cc51` as `repro/teaql-rs`.
2. With Generator 4.3.0 at the commit above, generate the Rust `rust-lib-core` SDK for the following model. Put its generated `lib/` directory at `repro/generated/lib/`; keep the SDK source unchanged.
3. Save the manifest as `repro/Cargo.toml`, the observer as `repro/src/main.rs`, and the selected input as `repro/cases.json`.
4. Run from `repro/`:

```bash
TEAQL_GENERATED_SAMPLE_PROGRESS_CASES="$PWD/cases.json" cargo run --manifest-path Cargo.toml
```

The standalone manifest explicitly declares the observer's direct imports and patches all six TeaQL crates to the same local 8.2.0 source, so the domain SDK and observer share one runtime.

<details>
<summary>Exact model</summary>

```xml
<root name="cpp_sample_progress_8_2_0" teaql_rs_version="8.2.0" teaql_rs_generated_symbols="true" org="teaql" data_service="sqlite">
    <platform name="string()" />
    <school platform="platform(contextRoot=true)" name="string()" rank="integer()"
            _audit_mask_fields="name" />
    <academy _parent="school" campus_code="string()" />
    <research_academy _parent="academy" budget="number()" />
</root>
```

Model SHA-256: `8cced7186613e77c0b145696b6c4512857ad967c98a8d25e56db6073d2d2479a`.

</details>

<details>
<summary>Standalone Cargo.toml</summary>

```toml
[package]
name="teaql-issue-repro"
version="0.0.0"
edition="2024"
[workspace]
[dependencies]
domain={package="cpp-sample-progress-8-2-0-core",path="generated/lib"}
teaql-core={path="teaql-rs/teaql-core"}
serde_json="1"
teaql-runtime={path="teaql-rs/teaql-runtime"}
teaql-provider-sqlite={path="teaql-rs/teaql-provider-sqlite"}
rusqlite={version="=0.41.1",features=["bundled","column_decltype","functions","collation"]}
log="0.4"
[patch.crates-io]
teaql-core={path="teaql-rs/teaql-core"}
teaql-macros={path="teaql-rs/teaql-macros"}
teaql-runtime={path="teaql-rs/teaql-runtime"}
teaql-data-service={path="teaql-rs/teaql-data-service"}
teaql-sql={path="teaql-rs/teaql-sql"}
teaql-provider-sqlite={path="teaql-rs/teaql-provider-sqlite"}
```

</details>

<details>
<summary>Selected cases.json</summary>

```json
{
  "cases": [
    {
      "id": "inherited/000",
      "family": "inherited",
      "input": {
        "module": "plain",
        "root": "normal",
        "scale": "Tiny",
        "seed": 0,
        "rounds": 1
      }
    }
  ]
}
```

</details>

<details>
<summary>Complete unchanged executed Rust observer (128 lines)</summary>

```rust
//! Observe the current unchanged inherited sample entry and its actual Info facade.
extern crate log;
extern crate rusqlite;
extern crate teaql_provider_sqlite;
use serde_json::{Value as Json,json};
use teaql_provider_sqlite::SqliteProviderExt;
use std::{future::Future,io::{self,BufRead},sync::{Arc,Mutex},task::{Context,Poll,Wake,Waker}};
struct NoWake;
impl Wake for NoWake {fn wake(self:Arc<Self>) {}}
fn wait<T>(future:impl Future<Output=T>)->T {
    let mut future=Box::pin(future);let waker=Waker::from(Arc::new(NoWake));let mut context=Context::from_waker(&waker);
    loop {if let Poll::Ready(value)=future.as_mut().poll(&mut context) {return value;}}
}
fn table(connection:&rusqlite::Connection,name:&str)->Json {
    let exists=connection.query_row("SELECT count(*) FROM sqlite_master WHERE type='table' AND name=?1",[name],|row|row.get::<_,i64>(0)).unwrap()!=0;
    if !exists { return Json::Null; }
    let mut statement=connection.prepare(&format!("SELECT * FROM {name} ORDER BY 1")).unwrap();
    let names=statement.column_names().into_iter().map(str::to_owned).collect::<Vec<_>>();
    let values=statement.query_map([],|row|{
        let mut result=serde_json::Map::new();
        for (index,name) in names.iter().enumerate() {
            let value=match row.get_ref(index).unwrap() {
                rusqlite::types::ValueRef::Null=>Json::Null,
                rusqlite::types::ValueRef::Integer(v)=>json!(v),
                rusqlite::types::ValueRef::Real(v)=>json!(v),
                rusqlite::types::ValueRef::Text(v)=>json!(std::str::from_utf8(v).unwrap()),
                _=>unreachable!(),
            };
            result.insert(name.clone(),value);
        }
        Ok(Json::Object(result))
    }).unwrap().map(Result::unwrap).collect::<Vec<_>>();
    json!(values)
}

fn snapshot(connection:&rusqlite::Connection)->Json {
    json!({"platform":table(connection,"platform_data"),"school":table(connection,"school_data"),
           "academy":table(connection,"academy_data"),"research":table(connection,"research_academy_data"),
           "ids":table(connection,"teaql_id_space"),"autocommit":connection.is_autocommit()})
}
fn observe(input:&Json)->Json {
    let pool=Arc::new(Mutex::new(rusqlite::Connection::open_in_memory().unwrap()));
    let module=match input["module"].as_str().unwrap() {
        "plain"=>domain::module(),"checker"=>domain::module_with_checkers(),
        "behavior"=>domain::module_with_behaviors(),_=>domain::module_with_behaviors_and_checkers(),
    };
    let mut user_context=module.into_context();
    let transport=domain::DataServiceMutationExecutor::new(pool.clone());
    user_context.set_internal_id_generator(domain::DataServiceIdGenerator::from_executor(transport.clone()));
    user_context.use_sqlite_provider(transport.clone());
    let executor=domain::ServiceRuntimeExecutor::new(transport);user_context.register_executor(executor.clone());user_context.insert_resource(executor);
    user_context.disable_sql_log();
    let schema_error=wait(user_context.ensure_schema()).err().map(|e|e.to_string());
    if schema_error.is_some() {return json!({"schema_error":schema_error});}
    {
        let connection=pool.lock().unwrap();
        match input["root"].as_str().unwrap() {
            "missing"=>connection.execute_batch("DELETE FROM platform_data;").unwrap(),
            "modified"=>connection.execute_batch("UPDATE platform_data SET name='application root',version=4 WHERE id=1;").unwrap(),
            _=>{},
        }
        if let Some(target)=input.get("fault").and_then(Json::as_str) {
            assert!(["school","academy","research_academy"].contains(&target));
            connection.execute_batch(&format!("CREATE TRIGGER sample_failure BEFORE INSERT ON {target}_data WHEN NEW.id=3 BEGIN SELECT RAISE(ABORT,'sample fixture write failed'); END;")).unwrap();
        }
    }
    user_context.enable_all_sql_log();
    let mut rounds=Vec::new();
    for _ in 0..input["rounds"].as_u64().unwrap() {
        user_context.clear_sql_logs();
        let before=snapshot(&pool.lock().unwrap());
        let scale=if input["scale"]=="Small" {domain::SampleDataScale::Small} else if input["scale"]=="Medium" {domain::SampleDataScale::Medium} else {domain::SampleDataScale::Tiny};
        let result=wait(domain::generate_sample_data(&user_context,domain::SampleDataPlan {scale,seed:input["seed"].as_u64().unwrap()}));
        let report=match result {
            Ok(report)=>json!({"generated":report.generated,"skipped":report.skipped.iter().map(|s|json!({"entity":s.entity,"reason":s.reason})).collect::<Vec<_>>(),"error":null}),
            Err(error)=>json!({"error":error.to_string()}),
        };
        let logs=user_context.sql_logs().iter().map(|e|json!({
            "context":format!("{:?}",e.log_context),"operation":format!("{:?}",e.operation),
            "sql":e.sql,"params":e.params.iter().map(|v|format!("{v:?}")).collect::<Vec<_>>(),
            "comment":e.comment,"purpose":e.purpose,"audit_reason":e.audit_reason,
            "trace":format!("{:?}",e.trace_path),"trace_chain":format!("{:?}",e.trace_chain),"debug_sql":e.debug_sql,"pretty_sql":e.pretty_sql,
            "result_count":e.result_count,"result_type":e.result_type,"affected_rows":e.affected_rows,"summary":e.result_summary,
        })).collect::<Vec<_>>();
        rounds.push(json!({"before":before,"report":report,"after":snapshot(&pool.lock().unwrap()),"logs":logs}));
    }
    json!({"schema_error":null,"rounds":rounds})
}

struct Collector {
    enabled:std::sync::atomic::AtomicBool,
    records:Mutex<Vec<Json>>,
}
static LOGGER:Collector=Collector {
    enabled:std::sync::atomic::AtomicBool::new(false),
    records:Mutex::new(Vec::new()),
};
impl log::Log for Collector {
    fn enabled(&self,metadata:&log::Metadata)->bool {
        self.enabled.load(std::sync::atomic::Ordering::Relaxed)
            && metadata.level()==log::Level::Info
            && metadata.target().ends_with("::sample_data")
    }
    fn log(&self,record:&log::Record) {
        if self.enabled(record.metadata()) {
            self.records.lock().unwrap().push(json!({
                "level":record.level().to_string(),"target":record.target(),
                "message":record.args().to_string(),
            }));
        }
    }
    fn flush(&self) {}
}
fn main() {
    log::set_logger(&LOGGER).unwrap();
    log::set_max_level(log::LevelFilter::Info);
    let input=include_str!(env!("TEAQL_GENERATED_SAMPLE_PROGRESS_CASES"));
    let corpus:Json=serde_json::from_str(input).unwrap();
    let cases:Vec<_>=corpus["cases"].as_array().unwrap().iter().map(|case| {
        LOGGER.records.lock().unwrap().clear();
        LOGGER.enabled.store(case["input"]["enabled"].as_bool().unwrap_or(false),
            std::sync::atomic::Ordering::Relaxed);
        let outcome=observe(&case["input"]);
        let records=LOGGER.records.lock().unwrap().clone();
        json!({"id":case["id"],"value":{"outcome":outcome,"records":records}})
    }).collect();
    println!("{}",json!({"input":input,"cases":cases}));
}
```

Observer SHA-256: `95b32d0a607a2722b98f2fbde843b80e3ca9f589407014d912905e65dd2bf730`.

</details>

## Retained evidence identity

The full original observation is retained by the C++ migration project as `m6_generated_sample_progress_original_worker.json` (75,550,831 bytes), SHA-256 `e847533201553541bfe7cca12b9a37b5373559406192fa1d27f54d24c1ad58a3`. The issue includes the exact source/model and the relevant observed excerpt above, rather than requiring access to that large local receipt.
