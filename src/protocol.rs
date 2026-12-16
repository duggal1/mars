#[cfg(target_os="macos")]
const INSTRUCTIONS: &str=include_str!("../integration/context.txt");
#[cfg(target_os="macos")]
const IMAGE_TYPE: &str="image/jpeg";
use super::*;
#[cfg(not(target_os="macos"))]
pub const TOOLS:&str=include_str!("../integration/portable.json");
#[cfg(target_os="macos")]
pub const TOOLS:&str=include_str!("../integration/tools.json");
fn reply(msg:&V,client:&str,token:&str,tools:&V)->Option<V>{
    let id=msg.get("id")?;
    let err=|c:i32,x:&str|Some(json!({"jsonrpc":"2.0","id":id,"error":{"code":c,"message":x}}));
    let p=&msg["params"];
    let result=match msg["method"].as_str().unwrap_or("") {
        "initialize"=>{
            let v=match p["protocolVersion"].as_str(){
                Some(s @ ("2024-11-05"|"2025-03-26"|"2025-06-18"|"2025-11-25"))=>s,
                _=>"2025-11-25"
            };
            json!({"protocolVersion":v,"capabilities":{"tools":{"listChanged":cfg!(target_os="macos")}},
                "serverInfo":{"name":"mars","version":env!("CARGO_PKG_VERSION")},"instructions":INSTRUCTIONS})
        }
        "ping"=>json!({}),
        "tools/list"=>json!({"tools":tools}),
        "tools/call"=>{
            let name=&p["name"];
            let spec=tools.as_array()?.iter().find(|t|&t["name"]==name);
            let Some(spec)=spec else{return err(-32602,"Unknown Mars tool")};
            let mut args=p.get("arguments").cloned().unwrap_or(json!({}));
            if !args.is_object(){return err(-32602,"Expected an object")}
            for (key,val) in args.as_object()?{
                let t=&spec["inputSchema"]["properties"][key];
                let good=match t["type"].as_str(){
                    Some("string")=>val.is_string(),Some("number")=>val.is_number(),Some("integer")=>val.is_i64(),
                    Some("array")=>val.as_array().is_some_and(|a|a.len()<=1000&&a.iter().all(|x|x.is_string())),
                    Some("boolean")=>val.is_boolean(),_=>false
                };
                if !good{return err(-32602,&format!("Invalid argument: {key}"))}
            }
            if !args["request_id"].is_string(){args["request_id"]=json!(format!("{}-{}",std::process::id(),id));}
            let mut data=rpc(&json!({"op":name,"args":args,"client":client,"token":token})).unwrap_or_else(|e|fail(if e.contains("start within"){"MARS_APP_STARTUP_TIMEOUT"}else{"MARS_IPC_ERROR"},&e,true));
            let mut blocks=Vec::new();
            let wave=data.as_object_mut().and_then(|o|o.remove("_wav"));
            let images=data.as_object_mut().and_then(|o|o.remove("_images"));
            blocks.push(json!({"type":"text","text":data.to_string()}));
            if let Some(V::String(wav))=wave{
                blocks.push(json!({"type":"audio","mimeType":"audio/wav","data":wav}));
            }
            if let Some(V::Array(images))=images {
                for b in images{blocks.push(json!({"type":"image","data":b,"mimeType":IMAGE_TYPE}))}
            }
            json!({"content":blocks,"isError":data.get("error").is_some()})
        }
        _=>return err(-32601,"Method not found")
    };
    Some(json!({"jsonrpc":"2.0","id":id,"result":result}))
}
pub fn listen(client:&str)->Result<()>{
    let tools:V=serde_json::from_str(TOOLS).map_err(|e|e.to_string())?;
    let client=match client{"codex"=>"codex","claude"=>"claude",_=>"mcp"};
    // Keep timers and control calls independent of a slower burst on the same connection.
    let mut tools=std::sync::Arc::new(tools);
    #[cfg(target_os="macos")]
    let mut updated=None;
    let token:std::sync::Arc<String>=std::sync::Arc::new(std::env::var("MARS_CLIENT_TOKEN").unwrap_or_default());
    let mut inflight:Vec<thread::JoinHandle<()>>=Vec::new();
    let mut input=io::stdin().lock();
    loop{
        let mut line=String::new();
        if (&mut input).take(MAX).read_line(&mut line).map_err(|e|e.to_string())?==0{break}
        if line.len() as u64>=MAX{return Err("Message too large".into())}
        let message=serde_json::from_str::<V>(&line);
        // After an update, offer the new version's tools without a restart.
        #[cfg(target_os="macos")]
        if message.as_ref().is_ok_and(|m|matches!(m["method"].as_str(),Some("tools/call"|"tools/list")))&&stale(){
            let now=origin().and_then(|(p,_)|stamp(p));
            if now.is_some()&&now!=updated{
                if let Some(fresh)=installed("tools",b"").ok().and_then(|t|serde_json::from_slice::<V>(&t).ok()).filter(V::is_array){
                    updated=now;
                    if fresh!=*tools{
                        tools=std::sync::Arc::new(fresh);
                        println!("{}",json!({"jsonrpc":"2.0","method":"notifications/tools/list_changed"}));
                    }
                }
            }
        }
        let response=match message{
            Ok(msg) if msg["method"]=="tools/call"=>{
                inflight.retain(|task|!task.is_finished());
                if inflight.len()>=16{
                    Some(json!({"jsonrpc":"2.0","id":msg["id"],"error":{"code":-32000,"message":"16 calls in flight. Batch sources or retry."}}))
                }else{
                    let tools=tools.clone();let token=token.clone();
                    inflight.push(thread::spawn(move||{
                        if let Some(v)=reply(&msg,client,&token,&tools){println!("{v}")}
                    }));
                    None
                }
            }
            Ok(msg)=>reply(&msg,client,&token,&tools),
            Err(_)=>Some(json!({"id":null,"jsonrpc":"2.0","error":{"code":-32700,"message":"Parse error"}}))
        };
        if let Some(r)=response{println!("{r}");}
    }
    for task in inflight{let _=task.join();}
    Ok(())
}
#[cfg(test)] mod tests{
    use super::*;
    #[test]fn handshake(){
        let tools:V=serde_json::from_str(TOOLS).unwrap();
        let r=reply(&json!({"method":"tools/list","id":0}),"codex","",&tools).unwrap();
        assert_eq!(r["result"]["tools"].as_array().unwrap().len(),if cfg!(target_os="macos"){9}else{3});
        assert!(reply(&json!({"method":"notifications/initialized"}),"claude","",&tools).is_none());
        assert_eq!(reply(&json!({"method":"tools/call","params":{"name":"setup"},"id":3}),"codex","",&tools).unwrap()["error"]["code"],-32602);
    }
}
