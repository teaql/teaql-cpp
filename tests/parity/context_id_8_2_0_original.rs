use serde_json::{Value as Json,json};
use std::{collections::BTreeMap,io::{self,BufRead},sync::{Arc,Mutex}};
use teaql_core::{DataType,EntityDescriptor,PropertyDescriptor};
use teaql_runtime::{AtomicCounterIdGenerator,InMemoryMetadataStore,InternalIdGenerator,
    RuntimeError,RuntimeLogger,RuntimeLoggingOptions,UserContext};

struct State { calls:Vec<String>, counters:BTreeMap<String,u64> }
struct Ids { mode:String, seed:u64, state:Arc<Mutex<State>>, counter:AtomicCounterIdGenerator }
impl InternalIdGenerator for Ids {
    fn generate_id(&self,entity:&str)->Result<u64,RuntimeError> {
        let mut state=self.state.lock().unwrap();
        state.calls.push(entity.into());
        match self.mode.as_str() {
            "fixed"=>Ok(self.seed),
            "error"=>Err(RuntimeError::IdGeneration("configured failure: canary 学校".into())),
            "counter"=>self.counter.generate_id(entity),
            "family"=>{
                let value=state.counters.entry(entity.into()).or_insert(self.seed);
                *value=value.checked_add(1).ok_or_else(||RuntimeError::IdGeneration("family counter exhausted".into()))?;
                Ok(*value)
            },
            _=>panic!("invalid fixture mode"),
        }
    }
}

fn metadata(mode:&str,root:&str)->InMemoryMetadataStore {
    let base=EntityDescriptor::new(root).property(PropertyDescriptor::new("id",DataType::U64).id());
    let middle=EntityDescriptor::new("Academy").inherits(base.clone());
    let leaf=EntityDescriptor::new("TrainingAcademy").inherits(middle.clone());
    let mut result=InMemoryMetadataStore::new();
    if mode=="all" {result.register(base);result.register(middle);}
    result.register(leaf);
    result
}

fn encode(result:Result<Option<u64>,RuntimeError>)->Json {
    match result {Ok(value)=>json!({"ok":true,"value":value}),Err(error)=>json!({"ok":false,"error":error.to_string()})}
}

fn context()->UserContext {
    let logger=RuntimeLogger::new(RuntimeLoggingOptions {
        environment:Some(BTreeMap::from([("TEAQL_LOG_ENDPOINT".into(),"off".into())])),
        ..Default::default()
    }).unwrap();
    UserContext::new_with_logger(Arc::new(logger))
}

fn observe(input:&Json)->Json {
    let mut user_context=context();
    let mode=input["mode"].as_str().unwrap();
    let metadata_mode=input["metadata"].as_str().unwrap();
    if metadata_mode!="none" {user_context.set_metadata(metadata(metadata_mode,"School"));}
    let state=Arc::new(Mutex::new(State {calls:vec![],counters:BTreeMap::new()}));
    if mode!="none" {
        let seed=input["seed"].as_u64().unwrap();
        user_context.set_internal_id_generator(Ids {mode:mode.into(),seed,state:state.clone(),counter:AtomicCounterIdGenerator::new(seed)});
    }
    let mut steps=vec![];
    for action in input["actions"].as_array().unwrap() {
        let result=match action["op"].as_str().unwrap() {
            "generate"=>encode(user_context.generate_id(action["entity"].as_str().unwrap())),
            "next"=>encode(user_context.next_id(action["entity"].as_str().unwrap()).map(Some)),
            "metadata"=>{user_context.set_metadata(metadata("all",action["root"].as_str().unwrap()));json!({"changed_metadata":true})},
            _=>panic!("invalid fixture operation"),
        };
        steps.push(json!({"result":result,"calls":state.lock().unwrap().calls}));
    }
    let other_user_context=context();
    json!({"id":input["id"],"steps":steps,"fallback_after":encode(other_user_context.next_id("Fallback").map(Some))})
}

pub(super) fn main() {
    for line in io::stdin().lock().lines() {
        let input:Json=serde_json::from_str(&line.unwrap()).unwrap();
        println!("{}",observe(&input));
    }
}
