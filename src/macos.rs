// The GUI is the only owner of capture access. stdio clients share it.
use serde_json::{json,Value as V};
use std::{fs,io::{self,Read,Write,BufRead},os::unix::{fs::{DirBuilderExt,MetadataExt},net::{UnixListener,UnixStream}},path::PathBuf,process::Command,sync::atomic::{AtomicUsize,Ordering},thread,time::Duration};
mod setup;
mod protocol;
mod guard;
type Result<T>=std::result::Result<T,String>;
#[cfg(target_os="macos")]
extern "C" {
    fn mars_main()->i32;
    fn mars_peer(fd:i32)->i32;
    fn mars_call(input:*const std::ffi::c_char)->*mut std::ffi::c_char;
    fn mars_enroll(name:*const std::ffi::c_char)->*mut std::ffi::c_char;
    fn mars_headless(on:i32);
    fn free(p:*mut std::ffi::c_void);
}
extern "C" { fn getuid()->u32; }
const MAX: u64=2_097_152;
#[cfg(target_os="macos")]
fn enroll(client:&str)->Result<String>{
    use std::ffi::{CStr,CString};
    let c=CString::new(client).map_err(|e|e.to_string())?;
    unsafe{
        let p=mars_enroll(c.as_ptr());
        if p.is_null(){return Err("Could not read the Mars client credential from the Keychain".into())}
        let s=CStr::from_ptr(p).to_string_lossy().into_owned();free(p.cast());Ok(s)
    }
}
#[cfg(not(target_os="macos"))]
fn enroll(_:&str)->Result<String>{Err("Mars requires macOS".into())}
fn fail(code:&str,msg:&str,retry:bool)->V{json!({"ok":false,"code":code,"error":msg,"retryable":retry})}
fn doctor()->Result<V>{
    let exe=std::env::current_exe().map_err(|e|e.to_string())?;
    let run=|c:&str,a:&[&str]|Command::new(c).args(a).output().map(|o|String::from_utf8_lossy(&[o.stdout,o.stderr].concat()).into_owned()).unwrap_or_default();
    let sig=bundle().ok().map(|b|run("/usr/bin/codesign",&["-dv","--verbose=2",&b.to_string_lossy()])).unwrap_or_default();
    let pick=|k:&str|sig.lines().filter(|l|l.starts_with(k)).collect::<Vec<_>>().join("; ");
    let procs=run("/usr/bin/pgrep",&["-fl","Mars.app/Contents/MacOS/mars"]);
    let app=rpc(&json!({"op":"policy","args":{"action":"list"},"client":"terminal","token":enroll("terminal")?}));
    Ok(json!({"executable":exe,"size_bytes":fs::metadata(&exe).map(|m|m.len()).unwrap_or(0),
      "signature":{"identifier":pick("Identifier"),"authority":pick("Authority"),"signature":pick("Signature")},
      "processes":procs.lines().collect::<Vec<_>>(),
      "app":app.unwrap_or_else(|e|fail("MARS_IPC_ERROR",&e,true)),
      "setup":setup::run("status",&[]).unwrap_or(json!({}))}))
}
fn endpoint()->Result<PathBuf>{
    let uid=unsafe{getuid()};
    let d=PathBuf::from(format!("/tmp/io.mars.media-{uid}"));
    if let Err(e)=fs::DirBuilder::new().mode(0o700).create(&d){
        if e.kind()!=io::ErrorKind::AlreadyExists {return Err(e.to_string())}
    }
    let meta=fs::symlink_metadata(&d).map_err(|e|e.to_string())?;
    if !meta.is_dir() || meta.uid()!=uid || meta.mode()&0o077!=0 {return Err("Unsafe IPC directory".into())}
    Ok(d.join("app.sock"))
}
fn bundle()->Result<PathBuf>{
    std::env::current_exe().ok().and_then(|p|p.ancestors().nth(3).map(|p|p.to_owned()))
      .filter(|p|p.extension().and_then(|s|s.to_str())==Some("app")).ok_or("Install Mars.app first".into())
}
fn launch(background:bool)->Result<()>{
    let mut c=Command::new("/usr/bin/open"); if background {c.args(["-g","-j"]);}
    c.arg(bundle()?); if background {c.args(["--args","headless"]);}
    if c.status().map_err(|e|e.to_string())?.success(){Ok(())}else{Err("Could not launch Mars.app".into())}
}
fn rpc(v:&V)->Result<V>{
    let path=endpoint()?;
    for attempt in 0..160{
        if let Ok(mut stream)=UnixStream::connect(&path){
            #[cfg(target_os="macos")]
            if unsafe{mars_peer(std::os::fd::AsRawFd::as_raw_fd(&stream))}==0{
                return Err("Another build owns this socket. Quit Mars and open the installed copy.".into());
            }
            let _=stream.set_read_timeout(Some(Duration::from_secs(600)));
            let mut msg=v.to_string();
            if msg.len() as u64>=MAX{return Err("Request too large".into())}
            msg.push('\n');
            stream.write_all(msg.as_bytes()).map_err(|e|e.to_string())?;
            let mut reply=Vec::new();
            stream.take(64<<20).read_to_end(&mut reply).map_err(|e|e.to_string())?;
            return serde_json::from_slice(&reply).map_err(|e|format!("Invalid Mars response: {e}"))
        }
        if attempt==0 { launch(true)?; }
        thread::sleep(Duration::from_millis(50))
    }
    Err("Mars did not start within 8 seconds".into())
}
#[cfg(target_os="macos")]
fn serve(mut stream: UnixStream){
    use std::ffi::{CStr,CString};
    let _=stream.set_read_timeout(Some(Duration::from_secs(5)));
    let mut buf=String::new();
    if io::BufReader::new((&stream).take(MAX)).read_line(&mut buf).is_err()||!buf.ends_with('\n'){return}
    let pid=unsafe{mars_peer(std::os::fd::AsRawFd::as_raw_fd(&stream))};
    if pid==0{return}
    let Ok(mut envelope)=serde_json::from_str::<V>(&buf) else{return};
    if !envelope.is_object(){return}
    envelope["session"]=json!(pid);
    if let Ok(input)=CString::new(envelope.to_string()){
        unsafe{
            let p=mars_call(input.as_ptr());
            if !p.is_null(){
                let _=stream.write_all(CStr::from_ptr(p).to_bytes());
                free(p.cast());
            }
        }
    }
}
#[cfg(target_os="macos")]
fn app()->Result<()>{
    static ACTIVE:AtomicUsize=AtomicUsize::new(0);
    let path=endpoint()?;
    if UnixStream::connect(&path).is_ok(){return launch(false)}
    let _=fs::remove_file(&path);
    let listener=UnixListener::bind(&path).map_err(|e|e.to_string())?;
    thread::spawn(move ||{
        for mut s in listener.incoming().flatten(){
            if ACTIVE.load(Ordering::Relaxed)>=128{
                let _=s.write_all(br#"{"error":"Too many requests. Retry shortly."}"#); continue
            }
            ACTIVE.fetch_add(1,Ordering::Relaxed);
            thread::spawn(move||{serve(s);ACTIVE.fetch_sub(1,Ordering::Relaxed);});
        }
    });
    unsafe{mars_main();}
    let _=fs::remove_file(path);Ok(())
}
#[cfg(not(target_os="macos"))]
fn app()->Result<()>{Err("Mars requires macOS".into())}
fn execute()->Result<()>{
    let args:Vec<String>=std::env::args().skip(1).collect();
    let verb=args.first().map(String::as_str).unwrap_or("");
    let arg=|n:usize|args.get(n).map(String::as_str).unwrap_or("");
    match verb{
        "gui"=>app(),
        #[cfg(target_os="macos")]
        "headless"=>{unsafe{mars_headless(1)};app()},
        "" if std::env::var_os("MARS_TERMINAL").is_some()=>launch(false),
        ""=>app(),
        "open"=>launch(false),
        "mcp"=>protocol::listen(arg(1)),
        "hook"=>{println!("{}",json!({"hookSpecificOutput":{"hookEventName":"SessionStart","additionalContext":include_str!("../integration/context.txt").trim()}}));Ok(())},
        "guard"=>{
            // Fail open and stay local: a broken guard must never block the agent or start the app.
            let mut input=String::new();
            if io::stdin().lock().take(MAX).read_to_string(&mut input).is_ok(){if let Some(reply)=guard::check(&input){println!("{reply}")}}
            Ok(())
        },
        "doctor"=>{println!("{}",doctor()?);Ok(())},
        "setup"|"remove"|"status"=>{println!("{}",setup::run(verb,&args[1..])?);Ok(())},
        "help"|"--help"|"-h"=>{println!("{}",include_str!("../integration/help.txt"));Ok(())},
        "tools"=>{println!("{}",protocol::TOOLS);Ok(())},
        _=>{
            let (op,params)=match verb{
                "play"|"show"=>( "present",json!({"path":fs::canonicalize(arg(1)).map_err(|e|e.to_string())?,"action":verb})),
                "permissions"=>{
                    let act=match arg(1){""|"list"=>"list","revoke-all"=>"revokeAll","revoke"=>"revoke",_=>return Err("Use: mars permissions [list|revoke <client>|revoke-all]".into())};
                    ("policy",json!({"action":act,"client":arg(2)}))
                },
                "rename" if !arg(1).starts_with('{')=>("rename",json!({"ids":[arg(1)],"names":[args.get(2..).unwrap_or_default().join(" ")]})),
                "timer"=>("schedule",json!({"kind":"timer","seconds":arg(1).parse::<u64>().map_err(|_|"Specify seconds")?,"label":args[2..].join(" ")})),
                _=>(verb,serde_json::from_str(if arg(1).is_empty(){"{}"}else{arg(1)}).map_err(|e|e.to_string())?)
            };
            let mut params=params;if op=="capture"&&params.is_object()&&params.get("preview").is_none(){params["preview"]=json!(false);} // the terminal never shows the model preview
            let mut out=rpc(&json!({"op":op,"args":params,"client":"terminal","token":enroll("terminal")?}))?;
            if let Some(m)=out.as_object_mut(){m.remove("_images");m.remove("_wav");}
            if let Some(err)=out["error"].as_str(){return Err(err.into())}
            println!("{out}");Ok(())
        }
    }
}
fn main(){if let Err(e)=execute(){eprintln!("Mars: {e}");std::process::exit(1)}}
