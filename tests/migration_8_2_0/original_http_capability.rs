//! Public HTTP values, Context provider lookup and default cancellation.
use futures_util::FutureExt;
use serde_json::{Value as Json, json};
use std::{collections::BTreeMap, future::poll_fn, io::{self, BufRead}, sync::{Arc, Mutex}, task::Poll};
use teaql_core::{TraceKind, TraceNode};
use teaql_runtime::{HttpCall, HttpCancellation, HttpFailure, HttpIntentKind, HttpMethod,
    HttpRequestService, HttpResponse, HttpRetryMode, RuntimeLogger, RuntimeLoggingOptions, UserContext};

const FAILURES:[HttpFailure;10]=[HttpFailure::InvalidInput,HttpFailure::ProfileNotConfigured,
    HttpFailure::Timeout,HttpFailure::Cancelled,HttpFailure::RateLimited,HttpFailure::CircuitOpen,
    HttpFailure::ResponseTooLarge,HttpFailure::MalformedResponse,HttpFailure::AmbiguousOutcome,HttpFailure::UpstreamFailure];
fn bytes(value:&Json)->Vec<u8>{value.as_array().unwrap().iter().map(|n|u8::try_from(n.as_u64().unwrap()).unwrap()).collect()}
fn observe_call(input:&Json)->Json {
    let method=[HttpMethod::Get,HttpMethod::Post,HttpMethod::Put,HttpMethod::Delete][input["method"].as_u64().unwrap() as usize];
    let intent=[HttpIntentKind::Purpose,HttpIntentKind::Audit][input["intent_kind"].as_u64().unwrap() as usize];
    let retry=[HttpRetryMode::None,HttpRetryMode::ConfirmedIdempotent][input["retry"].as_u64().unwrap() as usize];
    let string=|key:&str|input[key].as_str().unwrap().to_owned();
    let factory=input["factory"].as_str().unwrap();
    let mut call=match factory {
        "get"=>HttpCall::get(string("profile"),string("path"),string("comment"),string("intent")),
        "post_text"=>HttpCall::post_text(string("profile"),string("path"),String::from_utf8(bytes(&input["body"])).unwrap(),string("comment"),string("intent")),
        _=>HttpCall::new(string("profile"),method,string("path"),input["headers"].as_array().unwrap().iter().map(|p|(p[0].as_str().unwrap().into(),p[1].as_str().unwrap().into())).collect(),
            bytes(&input["body"]),input["content_type"].as_str().map(str::to_owned),string("comment"),intent,string("intent"),retry),
    };
    if factory!="new" {call=call.map(|c|c.with_retry_mode(retry));}
    if let Some(parent)=input["parent"].as_array(){
        let kinds=[TraceKind::Operation,TraceKind::Request,TraceKind::Relation,TraceKind::Entity,
            TraceKind::Provider,TraceKind::Sql,TraceKind::Comment,TraceKind::Purpose,TraceKind::AuditReason];
        let nodes=parent.iter().map(|n|TraceNode::typed(kinds[n["kind"].as_u64().unwrap() as usize],
            n["name"].as_str().unwrap(),n["id"].as_u64(),n["comment"].as_str().unwrap())).collect();
        call=call.and_then(|c|c.with_parent_trace_chain(nodes));
    }
    match call {
        Err(error)=>json!({"ok":false,"error":error.to_string(),"debug":null,"data":null,"trace":null,"projection":null}),
        Ok(call)=>json!({"ok":true,"error":null,"debug":format!("{call:?}"),"data":{
            "profile":call.profile(),"method":call.method() as u32,"path":call.relative_path(),
            "headers":call.headers().iter().map(|(k,v)|json!([k,v])).collect::<Vec<_>>(),"body":call.body(),
            "content_type":call.content_type(),"comment":call.comment(),"intent_kind":call.intent_kind() as u32,
            "intent":call.intent(),"retry":call.retry_mode() as u32},
            "trace":call.business_trace_chain().iter().map(|n|json!({"kind":n.kind as u32,"name":n.entity_type,"id":n.entity_id,"comment":n.comment})).collect::<Vec<_>>(),
            "projection":call.business_trace_projection()}),
    }
}
fn observe_response(input:&Json)->Json {
    match HttpResponse::new(u16::try_from(input["status"].as_u64().unwrap()).unwrap(),bytes(&input["body"]),u8::try_from(input["attempts"].as_u64().unwrap()).unwrap()) {
        Err(error)=>json!({"ok":false,"error":error.to_string(),"debug":null,"status":null,"attempts":null,"body":null,"text_ok":null,"text":null,"json_ok":null,"json":null}),
        Ok(value)=>{let text=value.text();let json=value.json_value();json!({"ok":true,"error":null,
            "debug":format!("{value:?}"),"status":value.status(),"attempts":value.attempts(),"body":value.body(),
            "text_ok":text.is_ok(),"text":text.ok(),"json_ok":json.is_ok(),"json":json.ok()})}
    }
}
#[derive(Default)]
struct State{calls:usize,polls:usize,closed:usize,context_ok:bool}
struct Guard(Arc<Mutex<State>>);
impl Drop for Guard{fn drop(&mut self){self.0.lock().unwrap().closed+=1;}}
struct Service{state:Arc<Mutex<State>>,mode:String,failure:HttpFailure}
#[async_trait::async_trait]
impl HttpRequestService for Service {
    async fn execute(&self,user_context:&UserContext,call:&HttpCall)->Result<HttpResponse,HttpFailure>{
        {let mut s=self.state.lock().unwrap();s.calls+=1;s.context_ok&=user_context.trace_id()=="HTTP_PROBE"&&user_context.get_resource::<HttpCancellation>().is_some()&&call.profile()=="orders";}
        let _guard=Guard(self.state.clone());
        poll_fn(|_|{
            self.state.lock().unwrap().polls+=1;
            if ["pending_cancel","pending_drop","shared_pending_cancel"].contains(&self.mode.as_str()){return Poll::Pending;}
            if self.mode=="cancel_in_provider"{user_context.get_resource::<HttpCancellation>().unwrap().cancel();}
            Poll::Ready(if self.mode=="error"{Err(self.failure)}else{HttpResponse::new(200,b"{\"ok\":true}".to_vec(),1)})
        }).await
    }
}
fn outcome(value:Option<Result<HttpResponse,HttpFailure>>)->String{match value{None=>"pending".into(),Some(Ok(_))=>"ok".into(),Some(Err(e))=>e.to_string()}}
async fn observe_execution(input:&Json)->Json{
    let mode=input["mode"].as_str().unwrap();
    let state=Arc::new(Mutex::new(State{context_ok:true,..Default::default()}));
    let logger=Arc::new(RuntimeLogger::new(RuntimeLoggingOptions{environment:Some(BTreeMap::from([("TEAQL_LOG_ENDPOINT".into(),"off".into())])),..Default::default()}).unwrap());
    let mut user_context=UserContext::new_with_logger(logger).with_trace_id("HTTP_PROBE");
    let token=HttpCancellation::new();user_context.insert_resource(token.clone());
    if mode!="missing"{user_context.set_http_request_service(Arc::new(Service{state:state.clone(),mode:mode.into(),failure:FAILURES[input["failure"].as_u64().unwrap() as usize]}));}
    let service=user_context.http_requests().map(Arc::clone);
    let lookup=service.is_ok();let mut outcomes=Vec::new();
    if let Ok(service)=service{
        if mode=="cancelled_waiter"{
            let mut waiter=Box::pin(token.cancelled());
            if waiter.as_mut().now_or_never().is_some(){panic!("waiter must begin Pending");}
            outcomes.push("pending".into());token.cancel();
            if waiter.as_mut().now_or_never().is_none(){panic!("cancelled waiter must be ready");}
            outcomes.push("ok".into());
        }else{
            let call=HttpCall::get("orders","orders/1","load order","render order").unwrap();
            if mode=="pre_cancelled"{token.cancel();}
            let mut first=Box::pin(service.execute_cancellable(&user_context,&call,&token));
            if mode=="drop_unpolled"{outcomes.push("dropped".into());}
            else{
                outcomes.push(outcome(first.as_mut().now_or_never()));
                if mode=="shared_pending_cancel"{
                    let mut second=Box::pin(service.execute_cancellable(&user_context,&call,&token));
                    outcomes.push(outcome(second.as_mut().now_or_never()));token.cancel();
                    outcomes.push(outcome(first.as_mut().now_or_never()));
                    outcomes.push(outcome(second.as_mut().now_or_never()));
                }else if mode=="pending_cancel"{token.cancel();outcomes.push(outcome(first.as_mut().now_or_never()));}
                else if mode=="pending_drop"{outcomes.push("dropped".into());}
            }
        }
    }else{outcomes.push(HttpFailure::ProfileNotConfigured.to_string());}
    let state=state.lock().unwrap();
    json!({"lookup":lookup,"outcomes":outcomes,"calls":state.calls,"polls":state.polls,"closed":state.closed,"context_ok":state.context_ok,"token_cancelled":token.is_cancelled()})
}
#[tokio::main(flavor="current_thread")]
async fn main(){
    let input:Json=serde_json::from_str(&io::stdin().lock().lines().next().unwrap().unwrap()).unwrap();
    let result=match input["kind"].as_str().unwrap(){
        "call"=>observe_call(&input),"response"=>observe_response(&input),
        "control"=>json!({"control":teaql_runtime::http::contains_control(input["text"].as_str().unwrap())}),
        "execute"=>observe_execution(&input).await,_=>panic!("unknown input kind"),
    };
    println!("TEAQL_PROBE_RESULT {result}");
}
