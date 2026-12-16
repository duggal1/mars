// PreToolUse hook. Stops shell commands that would take over the user's browser or screen.
// It prevents mistakes; it is not a security boundary. Anything it cannot parse is allowed.
use serde_json::{json,Value as V};
use std::collections::VecDeque;

const REASON:&str="This would disturb the user's screen. For web pages call Mars record or capture with url. It runs in a hidden browser. Use MARS_VISIBLE=1 before the command only if the user explicitly asked to see it open.";
const BROWSERS:[&str;8]=["google chrome","google chrome canary","chromium","safari","arc","microsoft edge","brave browser","firefox"];
const BUNDLES:[&str;8]=["com.google.chrome","com.google.chrome.canary","org.chromium.chromium","com.apple.safari","company.thebrowser.browser","com.microsoft.edgemac","com.brave.browser","org.mozilla.firefox"];
const DEPTH:usize=4;

// One simple command: its words after quote removal, and any here-document it reads.
#[derive(Default,Debug)]
struct Cmd{words:Vec<String>,input:String}

struct Heredoc{end:String,indent:bool,cmd:usize}

struct Lexer<'a>{
    rest:std::iter::Peekable<std::str::Chars<'a>>,
    out:Vec<Cmd>,cmd:Cmd,word:Option<String>,skip:bool,
    docs:VecDeque<Heredoc>,depth:usize,
}
impl<'a> Lexer<'a>{
    fn new(text:&'a str,depth:usize)->Self{
        Lexer{rest:text.chars().peekable(),out:vec![],cmd:Cmd::default(),word:None,skip:false,docs:VecDeque::new(),depth}
    }
    fn push(&mut self,c:char){self.word.get_or_insert_with(String::new).push(c)}
    fn end_word(&mut self){
        if let Some(w)=self.word.take(){
            if self.skip{self.skip=false}else{self.cmd.words.push(w)}
        }
    }
    fn end_cmd(&mut self){
        self.end_word();self.skip=false;
        let cmd=std::mem::take(&mut self.cmd);
        // A pending here-document keeps its index even when the command has no words.
        if !cmd.words.is_empty()||self.docs.iter().any(|d|d.cmd==self.out.len()){self.out.push(cmd)}
    }
    fn eat(&mut self,c:char)->bool{self.rest.next_if_eq(&c).is_some()}
    // Text up to the matching parenthesis, aware of quotes.
    fn parens(&mut self)->String{
        let (mut text,mut level,mut quote)=(String::new(),1,None);
        while let Some(c)=self.rest.next(){
            match (quote,c){
                (Some('\''),'\'')|(Some('"'),'"')=>quote=None,
                (Some('\''),_)=>{}
                (_,'\\')=>{text.push(c);if let Some(n)=self.rest.next(){text.push(n)}continue}
                (None,'\''|'"')=>quote=Some(c),
                (None,'(')=>level+=1,
                (None,')')=>{level-=1;if level==0{break}}
                _=>{}
            }
            text.push(c);
        }
        text
    }
    fn nested(&mut self,text:&str){
        if self.depth<DEPTH{self.out.extend(parse(text,self.depth+1))}
        self.word.get_or_insert_with(String::new);
    }
    fn backticks(&mut self){
        let mut text=String::new();
        while let Some(c)=self.rest.next(){
            match c{'`'=>break,'\\'=>text.extend(self.rest.next()),_=>text.push(c)}
        }
        self.nested(&text);
    }
    fn double(&mut self){
        self.word.get_or_insert_with(String::new);
        while let Some(c)=self.rest.next(){
            match c{
                '"'=>return,
                '\\'=>match self.rest.next(){Some('\n')|None=>{}Some(n @ ('"'|'\\'|'$'|'`'))=>self.push(n),Some(n)=>{self.push('\\');self.push(n)}},
                '$' if self.eat('(')=>{let t=self.parens();self.nested(&t)}
                '`'=>self.backticks(),
                _=>self.push(c),
            }
        }
    }
    fn redirect(&mut self,c:char){
        // "2>" names a descriptor, not an argument.
        if self.word.as_ref().is_some_and(|w|w.chars().all(|d|d.is_ascii_digit())){self.word=None}
        self.end_word();
        if c=='<'&&self.eat('<'){
            if self.eat('<'){self.skip=true;return}
            let indent=self.eat('-');
            while self.rest.next_if(|c|*c==' '||*c=='\t').is_some(){}
            let mut end=String::new();
            while let Some(c)=self.rest.next_if(|c|!c.is_whitespace()&&!";&|<>()".contains(*c)){if !"'\"\\".contains(c){end.push(c)}}
            self.docs.push_back(Heredoc{end,indent,cmd:self.out.len()});
            return;
        }
        while self.rest.next_if(|c|matches!(c,'>'|'&'|'|')).is_some(){}
        self.skip=true;
    }
    fn heredocs(&mut self){
        while let Some(doc)=self.docs.pop_front(){
            let mut body=String::new();
            while self.rest.peek().is_some(){
                let mut line=String::new();
                for c in self.rest.by_ref(){if c=='\n'{break}line.push(c)}
                if (if doc.indent{line.trim_start_matches('\t')}else{&line})==doc.end{break}
                body.push_str(&line);body.push('\n');
            }
            if let Some(cmd)=self.out.get_mut(doc.cmd){cmd.input.push_str(&body)}
        }
    }
    fn run(mut self)->Vec<Cmd>{
        while let Some(c)=self.rest.next(){
            match c{
                '\''=>{self.word.get_or_insert_with(String::new);while let Some(n)=self.rest.next(){if n=='\''{break}self.push(n)}}
                '"'=>self.double(),
                '\\'=>match self.rest.next(){Some('\n')|None=>{}Some(n)=>self.push(n)},
                '`'=>self.backticks(),
                '$' if self.eat('(')=>{let t=self.parens();self.nested(&t)}
                '#' if self.word.is_none()=>while self.rest.next_if(|c|*c!='\n').is_some(){},
                '\n'=>{self.end_cmd();self.heredocs()}
                '&' if matches!(self.rest.peek(),Some('>'))=>{self.end_word();self.rest.next();self.redirect('>')}
                ';'|'&'|'|'|'('|')'=>self.end_cmd(),
                '<'|'>'=>self.redirect(c),
                c if c.is_whitespace()=>self.end_word(),
                c=>self.push(c),
            }
        }
        self.end_cmd();self.out
    }
}
fn parse(text:&str,depth:usize)->Vec<Cmd>{
    let mut out=vec![];
    for mut cmd in Lexer::new(text,depth).run(){
        let visible=strip(&mut cmd.words);
        if visible{continue}
        // sh -c '...', eval '...' and here-documents given to a shell run more commands.
        if let Some(script)=shell_script(&cmd){
            if depth<DEPTH{out.extend(parse(&script,depth+1))}
        }else{out.push(cmd)}
    }
    out
}
fn assignment(word:&str)->bool{
    word.split_once('=').is_some_and(|(k,_)|!k.is_empty()&&k.chars().all(|c|c.is_ascii_alphanumeric()||c=='_')&&!k.starts_with(|c:char|c.is_ascii_digit()))
}
// Removes keywords, assignments and wrappers so the program comes first. True if MARS_VISIBLE=1 was set.
fn strip(words:&mut Vec<String>)->bool{
    let (mut at,mut visible)=(0,false);
    while let Some(w)=words.get(at){
        match name(w){
            _ if assignment(w)=>{visible|=w=="MARS_VISIBLE=1";at+=1}
            "if"|"then"|"else"|"elif"|"do"|"while"|"until"|"!"|"{"|"time"=>at+=1,
            "command"|"exec"|"builtin"|"nohup"|"env"|"sudo"|"nice"|"caffeinate"|"timeout"|"gtimeout"|"xargs"=>{
                let limit=name(w).ends_with("timeout");at+=1;
                while words.get(at).is_some_and(|w|w.starts_with('-')){at+=1}
                if limit{at+=1}
            }
            _=>break,
        }
    }
    words.drain(..at.min(words.len()));visible
}
fn name(word:&str)->&str{word.rsplit('/').next().unwrap_or(word)}
fn shell_script(cmd:&Cmd)->Option<String>{
    let program=name(cmd.words.first()?);
    if program=="eval"{return Some(cmd.words[1..].join(" "))}
    if !["sh","bash","zsh","dash"].contains(&program){return None}
    let flag=cmd.words.iter().skip(1).position(|w|w.starts_with('-')&&!w.starts_with("--")&&w.contains('c'));
    flag.and_then(|i|cmd.words.get(i+2)).cloned().or_else(||(!cmd.input.is_empty()).then(||cmd.input.clone()))
}
fn browser(app:&str)->bool{
    let app=name(app.trim_end_matches('/')).to_lowercase();
    let app=app.trim_end_matches(".app");
    BROWSERS.contains(&app)||BUNDLES.contains(&app)
}
fn opens_browser(args:&[String])->bool{
    let (mut app,mut targets,mut at)=(None,vec![],0);
    while let Some(w)=args.get(at){
        at+=1;
        if w=="--args"{break}
        if w.starts_with("--")||!w.starts_with('-')||w.len()<2{if !w.starts_with("--"){targets.push(w)}continue}
        match w.chars().last(){
            Some('a'|'b')=>{app=args.get(at);at+=1}
            Some('R'|'e'|'t')=>return false, // reveals in Finder or opens a text editor
            _=>{}
        }
    }
    if let Some(app)=app{return browser(app)}
    targets.iter().any(|t|{
        let t=t.to_lowercase();
        t.starts_with("http://")||t.starts_with("https://")||t.ends_with(".html")||t.ends_with(".htm")||(t.trim_end_matches('/').ends_with(".app")&&browser(&t))
    })
}
fn scripts_screen(text:&str)->bool{
    let t=text.to_lowercase();
    let any=|words:&[&str]|words.iter().any(|w|t.contains(w));
    if t.contains("system events")&&any(&["keystroke","key code","click "]){return true}
    if t.contains("open location"){return true}
    let targets=BROWSERS.iter().chain(&BUNDLES).any(|b|t.contains(&format!("\"{b}\""))||t.contains(&format!("'{b}'")));
    targets&&any(&["activate","launch","set url","set the url","set index","set bounds","set active tab","set current tab","make new","close ","reload","execute","do javascript","openlocation","set frontmost"])
}
fn disturbs(cmd:&Cmd)->bool{
    let Some(first)=cmd.words.first() else{return false};
    let args=&cmd.words[1..];
    // The text of -c or -e style arguments, then standard input.
    let code=||args.iter().map(String::as_str).chain([cmd.input.as_str()]).collect::<Vec<_>>().join("\n");
    match name(first){
        "screencapture"=>true,
        "open"=>opens_browser(args),
        "osascript"=>scripts_screen(&code()),
        p if p.starts_with("python")=>args.windows(2).any(|w|w[0]=="-m"&&w[1]=="webbrowser")||
            ((args.iter().any(|a|a=="-c")||!cmd.input.is_empty())&&code().contains("webbrowser")),
        p if browser(p)=>!args.iter().any(|a|a.starts_with("--headless")||a=="--version"||a=="--help"),
        _=>false,
    }
}
// The hook reply, or None to leave the decision to the agent's normal permissions.
pub fn check(input:&str)->Option<V>{
    let event:V=serde_json::from_str(input).ok()?;
    let command=event["tool_input"]["command"].as_str()?;
    parse(command,0).iter().any(disturbs).then(||json!({"hookSpecificOutput":{
        "hookEventName":"PreToolUse","permissionDecision":"deny","permissionDecisionReason":REASON}}))
}

#[cfg(test)] mod tests{
    use super::*;
    fn denied(command:&str)->bool{check(&json!({"tool_name":"Bash","tool_input":{"command":command}}).to_string()).is_some()}
    #[test]fn stops_commands_that_reach_the_screen(){
        for c in [
            "open https://recent.design","open -g 'https://recent.design'","sleep 1 && open \"HTTPS://Recent.design\"",
            "open -a \"Google Chrome\" https://a.b","open -na Google\\ Chrome --args --new-window","open -b com.apple.Safari","open page.html",
            "open '/Applications/Google Chrome.app'","/usr/bin/open http://localhost:3000 2>/dev/null","FOO=1 open https://a.b",
            "cd web\nopen https://a.b","npm run dev & open http://localhost:5173","if true; then open https://a.b; fi",
            "(open https://a.b)","echo $(open https://a.b)","echo \"`open https://a.b`\"","bash -lc 'open https://a.b'","timeout 5 open https://a.b",
            "eval \"open https://a.b\"","bash <<'E'\nopen https://a.b\nE",
            "osascript -e 'tell application \"Google Chrome\" to activate'",
            "osascript <<'E'\ntell application \"System Events\"\n key code 125\nend tell\nE",
            "osascript -e 'tell application \"Safari\" to set URL of front document to \"x\"'",
            "osascript -l JavaScript -e 'Application(\"Google Chrome\").activate()'","osascript -e 'open location \"https://a.b\"'",
            "screencapture -x out.png","/usr/sbin/screencapture out.png","python3 -c \"import webbrowser;webbrowser.open('x')\"",
            "python3 -m webbrowser https://a.b","python3 - <<E\nimport webbrowser\nE",
            "'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome' https://a.b",
            "cat <<A > x\nhello\nA\nopen https://a.b",
        ]{assert!(denied(c),"allowed: {c}")}
    }
    #[test]fn leaves_everything_else_alone(){
        for c in [
            "","open .","open notes.txt","open -R page.html","open -a 'Visual Studio Code' index.html","open -a Finder .","curl https://a.b",
            "osascript -e 'tell application \"System Events\" to get name of first process whose frontmost is true'",
            "osascript -e 'tell application \"Google Chrome\" to get URL of active tab of front window'",
            "grep -rn 'screencapture' README.md","rg \"open https://\" src","git commit -m 'open https://a.b in Chrome; screencapture'",
            "git commit -F - <<'E'\nopen https://a.b\nscreencapture x\nE","cat > run.sh <<'E'\nopen https://a.b\nE","echo open https://a.b # ; open https://a.b",
            "npx playwright test","node shot.js","'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome' --headless=new https://a.b",
            "MARS_VISIBLE=1 open https://a.b","MARS_VISIBLE=1 osascript -e 'tell application \"Safari\" to activate'","python3 -m http.server","python3 webbrowser_test.py",
            "mars record '{\"url\":\"https://recent.design\"}'","echo 'unterminated","echo $((1+2)) > open","cat <<","$(","a \\",
        ]{assert!(!denied(c),"denied: {c}")}
        assert!(denied("MARS_VISIBLE=1 open https://a.b; open https://c.d"),"the exception covers one command");
    }
    #[test]fn ignores_bad_input(){
        for s in ["","{","[]","null","{\"tool_input\":{}}","{\"tool_input\":{\"command\":7}}"]{assert!(check(s).is_none())}
        let deep="$(".repeat(5000);assert!(!denied(&deep));
    }
    #[test]fn replies_in_the_hook_format(){
        let r=check(r#"{"tool_input":{"command":"open https://a.b"}}"#).unwrap();
        assert_eq!(r["hookSpecificOutput"]["hookEventName"],"PreToolUse");
        assert_eq!(r["hookSpecificOutput"]["permissionDecision"],"deny");
        assert!(r["hookSpecificOutput"]["permissionDecisionReason"].as_str().unwrap().contains("Mars record"));
    }
}
