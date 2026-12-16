use super::*;
use std::{env,os::unix::fs::{PermissionsExt,OpenOptionsExt},path::Path};
const SKILL:&str=include_str!("../integration/SKILL.md");
fn write(path:&Path,data:&[u8])->Result<()>{
    let dir=path.parent().ok_or("No parent")?;
    fs::create_dir_all(dir).map_err(|e|e.to_string())?;
    let tmp=dir.join(format!(".mars-{}.tmp",std::process::id()));
    let mut options=fs::OpenOptions::new();options.write(true).create_new(true).mode(0o600);
    let mut f=options.open(&tmp).map_err(|e|e.to_string())?;
    if let Ok(m)=path.metadata(){let _=f.set_permissions(fs::Permissions::from_mode(m.permissions().mode()&0o777));}
    let res=f.write_all(data).and_then(|_|f.sync_all()).and_then(|_|fs::rename(&tmp,path));
    if res.is_err(){let _=fs::remove_file(&tmp);}
    res.map_err(|e|e.to_string())
}
// The hooks Mars owns: context at session start, and the guard before shell commands.
// Codex has no confirmed name for its shell tool, so its guard sees every call and ignores those without a command.
fn hooks(exe:&str,codex:bool)->Vec<(&'static str,V)>{
    let exe=exe.replace('\'',"'\"'\"'");
    let item=|verb:&str|json!({"hooks":[{"type":"command","command":format!("'{exe}' {verb}"),"timeout":5}]});
    let mut guard=item("guard");
    if !codex{guard["matcher"]=json!("Bash")}
    vec![("SessionStart",item("hook")),("PreToolUse",guard)]
}
fn patch(mut doc:V,own:&[(&str,V)],remove:bool)->Result<V>{
    if !doc.is_object(){return Err("Expected settings object".into())}
    if doc.get("hooks").is_none(){doc["hooks"]=json!({})}
    if !doc["hooks"].is_object(){return Err("Invalid hooks object".into())}
    for (event,item) in own{
        if doc["hooks"].get(*event).is_none(){if remove{continue}doc["hooks"][*event]=json!([])}
        let items=doc["hooks"][*event].as_array_mut().ok_or(format!("Expected a {event} array"))?;
        items.retain(|v|v!=item);
        if !remove{items.push(item.clone())}
        else if items.is_empty(){doc["hooks"].as_object_mut().ok_or("Invalid hooks object")?.remove(*event);}
    }
    Ok(doc)
}
fn one(home:&Path,name:&str,op:&str)->Result<String>{
    let codex=match name{"codex"=>true,"claude"=>false,_=>return Err("Unknown client".into())};
    let base=if codex{env::var_os("CODEX_HOME").map(PathBuf::from).unwrap_or(home.join(".codex"))}
        else{env::var_os("CLAUDE_CONFIG_DIR").map(PathBuf::from).unwrap_or(home.join(".claude"))};
    let path=base.join(if codex{"hooks.json"}else{"settings.json"});
    let skill=if codex{home.join(".agents")}else{base.clone()}.join("skills/mars/SKILL.md");
    let state=home.join("Library/Application Support/Mars/Connections");
    let marker=state.join(name);
    let registered=marker.is_file();
    if op=="status"{return Ok(if registered&&skill.exists(){"Installed"}else{"Connect"}.into())}
    let remove=op=="remove";
    if remove&&!registered{return Err("No managed connection".into())}
    let exe=env::current_exe().map_err(|e|e.to_string())?.to_string_lossy().into_owned();
    if registered && fs::read_to_string(&marker).unwrap_or_default()!=exe{return Err("Remove the previous installation from its original path first".into())}
    for p in [&path,&skill]{
        if p.is_symlink(){return Err(format!("Refusing to replace symlink {}",p.display()))}
    }
    if skill.exists()&&!fs::read_to_string(&skill).unwrap_or_default().contains("name: mars"){return Err("A different mars skill exists. Back it up and move it first.".into())}
    let old=match fs::read(&path){Ok(x)=>x,Err(e) if e.kind()==io::ErrorKind::NotFound=>b"{}".to_vec(),Err(e)=>return Err(e.to_string())};
    let doc:V=serde_json::from_slice(&old).map_err(|e|format!("Fix {}: {e}",path.display()))?;
    let edited=patch(doc,&hooks(&exe,codex),remove)?;
    let bytes=serde_json::to_vec_pretty(&edited).map_err(|e|e.to_string())?;
    let dirs=env::var("PATH").unwrap_or_default();
    let binpath=format!("{dirs}:{}/.local/bin:/opt/homebrew/bin:/usr/local/bin:{}/.cargo/bin",home.display(),home.display());
    let cli=|args:&[&str]|{
        let output=Command::new(name).args(args).env("PATH",&binpath).output().map_err(|_|format!("Cannot find {name}. Run mars setup {name} from your terminal."))?;
        if !output.status.success(){return Err(format!("{name}: {}",String::from_utf8_lossy(&output.stderr).chars().take(260).collect::<String>()))}
        Ok(())
    };
    if path.exists()&&old!=bytes{
        let tag=std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap_or_default().as_nanos();
        write(&state.join(format!("{name}-{tag}.bak")),&old)?;
    }
    let cred=state.join(format!("{name}.cred"));
    if !remove{
        // Register with the enrolled credential. A client entry made before enrollment is replaced once; reruns change nothing.
        if !registered&&cli(&["mcp","get","mars"]).is_ok(){return Err("A different MCP entry named mars already exists".into())}
        let token=enroll(name)?;
        if !registered||fs::read_to_string(&cred).unwrap_or_default()!=token{
            let env=format!("MARS_CLIENT_TOKEN={token}");
            if registered{
                if codex{let _=cli(&["mcp","remove","mars"]);}else{let _=cli(&["mcp","remove","--scope","user","mars"]);}
            }
            if codex{cli(&["mcp","add","mars","--env",&env,"--",&exe,"mcp",name])?}
            else{cli(&["mcp","add","--transport","stdio","--scope","user","mars","-e",&env,"--",&exe,"mcp",name])?}
            write(&marker,exe.as_bytes())?;write(&cred,token.as_bytes())?;
        }
    }
    if remove{
        let found=Command::new(name).args(["mcp","get","mars"]).env("PATH",&binpath).output().map_err(|e|e.to_string())?;
        let summary=String::from_utf8_lossy(&found.stdout);
        if found.status.success()&&!summary.contains(exe.as_str()){return Err("The mars MCP command has changed. Check it before disconnecting.".into())}
        if codex{cli(&["mcp","remove","mars"])?}else{cli(&["mcp","remove","--scope","user","mars"])?}
    }
    if fs::read(&path).unwrap_or_else(|_|b"{}".to_vec())!=old{return Err("Settings changed externally. Check the MCP entry and retry.".into())}
    write(&path,&bytes)?;
    if remove{
        if skill.exists(){fs::remove_file(&skill).map_err(|e|e.to_string())?}
        fs::remove_file(marker).map_err(|e|e.to_string())?;let _=fs::remove_file(&cred);
    }else{write(&skill,SKILL.as_bytes())?;}
    Ok(if remove{"Removed"}else{"Installed"}.into())
}
pub fn run(op:&str,clients:&[String])->Result<V>{
    let home=PathBuf::from(std::env::var_os("HOME").ok_or("HOME missing")?);
    let mut out=json!({});
    for n in ["codex","claude"]{
        if op=="status"||clients.iter().any(|c|c==n){
            out[n]=json!(one(&home,n,op).unwrap_or_else(|e|format!("Error: {e}")));
        }
    }
    if out==json!({}){return Err("Select codex or claude".into())}
    Ok(out)
}
#[test]fn only_own_hooks(){
    let orig=json!({"untouched":42,"hooks":{"SessionStart":[{"other":true}]}});
    for codex in [true,false]{
        let own=hooks("/a/mars",codex);
        let add=patch(orig.clone(),&own,false).unwrap();
        assert_eq!(add["hooks"]["SessionStart"].as_array().unwrap().len(),2);
        assert_eq!(add["hooks"]["PreToolUse"][0]["hooks"][0]["command"],"'/a/mars' guard");
        assert_eq!(patch(add.clone(),&own,false).unwrap(),add);
        assert_eq!(patch(add,&own,true).unwrap(),orig);
        assert!(patch(json!({"hooks":[]}),&own,false).is_err());
        assert!(patch(json!({"hooks":{"PreToolUse":{}}}),&own,false).is_err());
    }
}
#[test]fn upgrades_and_keeps_other_guards(){
    let own=hooks("/a/mars",false);
    let other=json!({"matcher":"Bash","hooks":[{"type":"command","command":"other"}]});
    let old=json!({"hooks":{"SessionStart":[own[0].1],"PreToolUse":[other]}});
    let new=patch(old,&own,false).unwrap();
    assert_eq!(new["hooks"]["SessionStart"],json!([own[0].1]));
    assert_eq!(new["hooks"]["PreToolUse"],json!([other,own[1].1]));
    assert_eq!(patch(new,&own,true).unwrap()["hooks"],json!({"PreToolUse":[other]}));
}
