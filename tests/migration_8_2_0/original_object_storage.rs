//! Public value getters, trusted Context delegation and observed storage streams.
use futures_util::{FutureExt, StreamExt};
use serde_json::{Value as Json, json};
use std::{collections::BTreeMap, future::Future, io::{self, BufRead}, pin::Pin,
    sync::{Arc, Mutex}, task::{Context, Poll}, time::{Duration, SystemTime}};
use teaql_core::object_storage::*;
use teaql_runtime::{RuntimeLogger, RuntimeLoggingOptions, UserContext};
use teaql_runtime::object_storage::{ObjectStorageObserver, ObjectStorageProvider, StorageEvent, StorageInvocation};

const CODES:[StorageErrorCode;10]=[StorageErrorCode::InvalidInput,StorageErrorCode::NotConfigured,
    StorageErrorCode::NotFound,StorageErrorCode::AccessDenied,StorageErrorCode::Conflict,
    StorageErrorCode::Timeout,StorageErrorCode::Unavailable,StorageErrorCode::Unsupported,
    StorageErrorCode::TooLarge,StorageErrorCode::Io];
fn bytes(value:&Json)->Vec<u8>{value.as_array().unwrap().iter().map(|n|u8::try_from(n.as_u64().unwrap()).unwrap()).collect()}
fn ok(value:Json, debug:Option<String>)->Json{json!({"ok":true,"error":null,"debug":debug,"value":value})}
fn error(value:StorageError)->Json{json!({"ok":false,"error":format!("{:?}",value.0),"debug":null,"value":null})}
fn pairs(values:&BTreeMap<String,String>)->Json{json!(values.iter().map(|(k,v)|json!([k,v])).collect::<Vec<_>>())}
fn timestamp()->SystemTime{SystemTime::UNIX_EPOCH+Duration::new(100,2)}
fn metadata(key:&ObjectKey,size:u64)->ObjectMetadata{ObjectMetadata{key:key.clone(),size,content_type:None,etag:None,last_modified:None,custom_metadata:BTreeMap::new()}}
fn metadata_json(value:&ObjectMetadata)->Json{json!({"key":value.key.as_str(),"size":value.size,
    "content_type":value.content_type,"etag":value.etag,"custom_metadata":pairs(&value.custom_metadata),
    "last_modified":value.last_modified.map(|t|{let d=t.duration_since(SystemTime::UNIX_EPOCH).unwrap();json!([d.as_secs(),d.subsec_nanos()])})})}
fn observe_value(input:&Json)->Json {
    match input["kind"].as_str().unwrap(){
        "key"=>match ObjectKey::new(input["value"].as_str().unwrap()){
            Ok(value)=>ok(json!(value.as_str()),Some(format!("{value:?}"))),Err(e)=>error(e)},
        "put"=>{
            let mut result=PutOptions::new(input["size"].as_u64().unwrap(),[WriteMode::CreateOnly,WriteMode::Replace][input["mode"].as_u64().unwrap() as usize]);
            if let Some(value)=input["content_type"].as_str(){result=result.and_then(|o|o.with_content_type(value));}
            if let Some(value)=input["metadata"].as_array(){result=result.and_then(|o|o.with_metadata(value.iter().map(|p|(p[0].as_str().unwrap().into(),p[1].as_str().unwrap().into())).collect()));}
            match result{Err(e)=>error(e),Ok(value)=>ok(json!({"size":value.size(),"mode":value.mode() as u32,
                "content_type":value.content_type(),"metadata":pairs(value.metadata())}),Some(format!("{value:?}"))) }
        },
        "read"=>{
            let mut result=if input["default"].as_bool().unwrap(){Ok(ReadUrlOptions::default())}else{
                ReadUrlOptions::new(Duration::new(input["seconds"].as_u64().unwrap(),u32::try_from(input["nanos"].as_u64().unwrap()).unwrap()))};
            if let Some(mode)=input["disposition"].as_u64(){result=result.and_then(|o|o.with_disposition([Disposition::Inline,Disposition::Attachment][mode as usize],input["filename"].as_str()));}
            match result{Err(e)=>error(e),Ok(value)=>ok(json!({"seconds":value.lifetime().as_secs(),"nanos":value.lifetime().subsec_nanos(),"disposition":value.content_disposition()}),None)}
        },
        "url"=>{let value=ObjectReadUrl::new(input["value"].as_str().unwrap().into(),timestamp());ok(json!(value.as_str()),Some(format!("{value:?}")))},
        "error"=>{let value=StorageError(CODES[input["code"].as_u64().unwrap() as usize]);ok(json!(value.to_string()),Some(format!("{value:?}")))},
        "metadata"=>{let mut value=metadata(&ObjectKey::new("PRIVATE-KEY").unwrap(),3);
            value.content_type=Some("PRIVATE-TYPE".into());value.etag=Some("PRIVATE-ETAG".into());
            value.last_modified=Some(timestamp());value.custom_metadata.insert("private".into(),"PRIVATE-METADATA".into());
            ok(metadata_json(&value),Some(format!("{value:?}")))},
        _=>panic!("unknown value kind")
    }
}

#[derive(Default)]
struct State{calls:usize,source_polls:usize,source_closed:usize,provider_closed:usize,context_ok:bool,events:Vec<Json>}
struct Guard(Arc<Mutex<State>>);
impl Drop for Guard{fn drop(&mut self){self.0.lock().unwrap().provider_closed+=1;}}
struct Source{state:Arc<Mutex<State>>,chunks:Vec<Json>,index:usize,pending:bool}
impl futures_core::Stream for Source{
    type Item=Result<Bytes,StorageError>;
    fn poll_next(mut self:Pin<&mut Self>,cx:&mut Context<'_>)->Poll<Option<Self::Item>>{
        self.state.lock().unwrap().source_polls+=1;
        if self.pending{self.pending=false;cx.waker().wake_by_ref();return Poll::Pending;}
        if self.index==self.chunks.len(){return Poll::Ready(None);}
        let value=&self.chunks[self.index];
        let chunk=if let Some(e)=value["error"].as_u64(){Err(StorageError(CODES[e as usize]))}else{Ok(Bytes::from(bytes(&value["bytes"])))};
        self.index+=1;Poll::Ready(Some(chunk))
    }
}
impl Drop for Source{fn drop(&mut self){self.state.lock().unwrap().source_closed+=1;}}
fn source(input:&Json,state:Arc<Mutex<State>>)->ContentStream{
    Box::pin(Source{state,chunks:input["chunks"].as_array().unwrap().clone(),index:0,pending:input["pending_stream"].as_bool().unwrap()})
}
struct Observer(Arc<Mutex<State>>);
impl ObjectStorageObserver for Observer{
    fn record(&self,event:StorageEvent){let mut s=self.0.lock().unwrap();
        let value=json!({"operation":event.operation,"comment":event.comment,"trace":event.trace_id,"outcome":event.outcome,
            "source_closed":s.source_closed,"provider_closed":s.provider_closed});s.events.push(value);}
}
struct Provider{state:Arc<Mutex<State>>,input:Json}
impl Provider{
    async fn enter(&self,invocation:&StorageInvocation<'_>)->Guard{
        {let mut s=self.state.lock().unwrap();s.calls+=1;s.context_ok&=invocation.context().trace_id()==self.input["trace"].as_str().unwrap()
            &&invocation.comment()==self.input["comment"].as_str().unwrap();}
        let guard=Guard(self.state.clone());
        if self.input["pending_provider"].as_bool().unwrap(){std::future::pending::<()>().await;}
        guard
    }
    fn failure(&self)->Result<(),StorageError>{self.input["error"].as_u64().map_or(Ok(()),|i|Err(StorageError(CODES[i as usize])))}
}
#[async_trait::async_trait]
impl ObjectStorageProvider for Provider{
    async fn put(&self,inv:&StorageInvocation<'_>,key:&ObjectKey,mut content:ContentStream,options:&PutOptions)->Result<ObjectMetadata,StorageError>{
        let _guard=self.enter(inv).await;self.failure()?;
        while let Some(chunk)=content.next().await{let _=chunk?;}
        Ok(metadata(key,options.size()))
    }
    async fn get(&self,inv:&StorageInvocation<'_>,key:&ObjectKey)->Result<ObjectContent,StorageError>{
        let _guard=self.enter(inv).await;self.failure()?;
        Ok(ObjectContent{metadata:metadata(key,self.input["metadata_size"].as_u64().unwrap()),stream:source(&self.input,self.state.clone())})
    }
    async fn head(&self,inv:&StorageInvocation<'_>,key:&ObjectKey)->Result<Option<ObjectMetadata>,StorageError>{
        let _guard=self.enter(inv).await;self.failure()?;
        Ok(self.input["present"].as_bool().unwrap().then(||metadata(key,self.input["metadata_size"].as_u64().unwrap())))
    }
    async fn delete(&self,inv:&StorageInvocation<'_>,_:&ObjectKey)->Result<(),StorageError>{let _guard=self.enter(inv).await;self.failure()}
    async fn get_read_url(&self,inv:&StorageInvocation<'_>,_:&ObjectKey,_:&ReadUrlOptions)->Result<ObjectReadUrl,StorageError>{
        let _guard=self.enter(inv).await;self.failure()?;
        Ok(ObjectReadUrl::new("https://example.invalid/?secret=PRIVATE".into(),timestamp()))
    }
}
async fn resolve<T>(future:impl Future<Output=Result<T,StorageError>>,mode:&str)->Result<Option<T>,StorageError>{
    let mut future=Box::pin(future);
    if mode=="unpolled"{return Ok(None);}
    if mode=="provider_drop"{
        if future.as_mut().now_or_never().is_some(){panic!("expected pending provider");}
        return Ok(None);
    }
    future.await.map(Some)
}
async fn observe_runtime(input:&Json)->Json{
    let state=Arc::new(Mutex::new(State{context_ok:true,..Default::default()}));
    let logger=Arc::new(RuntimeLogger::new(RuntimeLoggingOptions{environment:Some(BTreeMap::from([("TEAQL_LOG_ENDPOINT".into(),"off".into())])),..Default::default()}).unwrap());
    let mut user_context=UserContext::new_with_logger(logger).with_trace_id(input["trace"].as_str().unwrap());
    user_context=user_context.with_object_storage_observer(Arc::new(Observer(state.clone())));
    if input["configured"].as_bool().unwrap(){user_context=user_context.with_object_storage(Arc::new(Provider{state:state.clone(),input:input.clone()}));}
    let key=ObjectKey::new("PRIVATE-KEY-CANARY").unwrap();
    let mode=input["mode"].as_str().unwrap();
    let mut output=match user_context.object_storage(input["comment"].as_str().unwrap()){
        Err(e)=>error(e),Ok(storage)=>{
            let action=input["action"].as_str().unwrap();
            let result:Result<Option<Json>,StorageError>=match action{
                "lookup"=>Ok(Some(json!(true))),
                "head"=>resolve(storage.head(&key),mode).await.map(|v|v.map(|o|o.map(|m|metadata_json(&m)).unwrap_or(Json::Null))),
                "exists"=>resolve(storage.exists(&key),mode).await.map(|v|v.map(|b|json!(b))),
                "delete"=>resolve(storage.delete(&key),mode).await.map(|v|v.map(|_|Json::Null)),
                "read_url"=>resolve(storage.get_read_url(&key,&ReadUrlOptions::default()),mode).await.map(|v|v.map(|u|json!(u.as_str()))),
                "put"|"put_bytes"=>{
                    let options=PutOptions::new(input["put_size"].as_u64().unwrap(),WriteMode::CreateOnly).unwrap();
                    if action=="put"{resolve(storage.put(&key,source(input,state.clone()),&options),mode).await.map(|v|v.map(|m|metadata_json(&m)))}
                    else{resolve(storage.put_bytes(&key,Bytes::from_static(b"abc"),&options),mode).await.map(|v|v.map(|m|metadata_json(&m)))}
                },
                "get_bytes"=>resolve(storage.get_bytes(&key,usize::try_from(input["maximum"].as_u64().unwrap()).unwrap()),mode).await.map(|v|v.map(|b|json!(b))),
                "get"=>match resolve(storage.get(&key),mode).await{
                    Err(e)=>Err(e),Ok(None)=>Ok(None),Ok(Some(mut content))=>{
                        if mode=="content_drop"{drop(content);Ok(None)}
                        else if mode=="partial_drop"{let _=content.stream.next().now_or_never();drop(content);Ok(None)}
                        else{let mut data=Vec::new();let mut failure=None;
                            while let Some(chunk)=content.stream.next().await{match chunk{Ok(b)=>data.extend_from_slice(&b),Err(e)=>{failure=Some(e);break;}}}
                            drop(content);failure.map_or(Ok(Some(json!(data))),Err)}
                    }
                },
                _=>panic!("unknown runtime action")
            };
            match result{Ok(Some(value))=>ok(value,None),Ok(None)=>ok(json!("dropped"),None),Err(e)=>error(e)}
        }
    };
    let state=state.lock().unwrap();
    output["state"]=json!({"calls":state.calls,"source_polls":state.source_polls,"source_closed":state.source_closed,
        "provider_closed":state.provider_closed,"context_ok":state.context_ok,"events":state.events});output
}
#[tokio::main(flavor="current_thread")]
async fn main(){
    let input:Json=serde_json::from_str(&io::stdin().lock().lines().next().unwrap().unwrap()).unwrap();
    let result=if input["kind"]=="runtime"{observe_runtime(&input).await}else{observe_value(&input)};
    println!("TEAQL_PROBE_RESULT {result}");
}
