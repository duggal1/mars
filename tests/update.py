"""Updates Mars underneath a live agent session. Uses a private copy, home folder and socket."""
import json,os,shutil,signal,subprocess,sys,tempfile,threading,time
from pathlib import Path

source=Path(sys.argv[1]).resolve()
tmp=Path(tempfile.mkdtemp(prefix="mars-update-")).resolve()
app=tmp/"Applications"/"Mars.app"; exe=app/"Contents/MacOS/mars"; trash=tmp/"Trash"
home=tmp/"home"; ipc=tmp/"ipc"
for folder in (app.parent,trash,home): folder.mkdir(parents=True)
ipc.mkdir(mode=0o700)
credentials=home/"Library/Application Support/Mars/Credentials"
credentials.mkdir(parents=True); token="ab"*32
(credentials/"claude").write_text(token); (credentials/"claude").chmod(0o600)
env={**os.environ,"HOME":str(home),"CFFIXED_USER_HOME":str(home),"MARS_IPC_DIR":str(ipc),"MARS_CLIENT_TOKEN":token}
copies=0

def copy(to): subprocess.run(["ditto",source,to],check=True)
def hosts():
    out=subprocess.run(["/bin/ps","-axo","pid=,command="],capture_output=True,text=True).stdout
    return [int(l.split()[0]) for l in out.splitlines() if l.split(None,1)[1]==f"{exe} headless"]
def swap(quit_host,delete=False,gap=0):
    """What install.sh does: two renames, then quit the old host."""
    global copies; copies+=1
    old=trash/f"Mars {copies}.app"; fresh=app.parent/"Mars.app.new"
    copy(fresh); app.rename(old); time.sleep(gap); fresh.rename(app)
    if quit_host:
        for pid in hosts(): os.kill(pid,signal.SIGTERM)
    if delete: shutil.rmtree(old)

class Agent:
    def __init__(self,environment=env):
        self.p=subprocess.Popen([exe,"mcp","claude"],env=environment,stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True); self.n=0; self.notes=[]
        self.ask("initialize",{"protocolVersion":"2025-06-18","capabilities":{}})
    def ask(self,method,params):
        self.n+=1; self.p.stdin.write(json.dumps({"jsonrpc":"2.0","id":self.n,"method":method,"params":params})+"\n"); self.p.stdin.flush()
        while True:
            m=json.loads(self.p.stdout.readline())
            if "id" in m: assert m["id"]==self.n; return m["result"]
            self.notes.append(m["method"])
    def library(self): return json.loads(self.ask("tools/call",{"name":"library","arguments":{"action":"list"}})["content"][0]["text"])
    def close(self): self.p.stdin.close(); self.p.wait(10)

def reached(reply,what):
    # The private home has no grant, so a denial from the host proves that it recognized the credential.
    assert "items" in reply or reply.get("code")=="MARS_ACCESS_DENIED",f"{what}: {reply}"
    print("ok",what)

watchdog=threading.Timer(150,lambda:os._exit(print("update test timed out",flush=True) or 1)); watchdog.daemon=True; watchdog.start()
try:
    copy(app)
    read,write=os.pipe(); os.close(read) # nobody is listening
    assert subprocess.run([exe,"tools"],stdout=write,env=env).returncode==0; os.close(write); print("ok a closed reader is not a crash")
    agent=Agent(); reached(agent.library(),"first call starts Mars")
    swap(True); reached(agent.library(),"open session works after an update")
    swap(True,delete=True); reached(agent.library(),"and after the old app is deleted")
    swap(False); reached(agent.library(),"and when the old host was still running")
    assert len(hosts())==1,hosts(); print("ok the old host made way")
    swap(False); fresh=Agent(); reached(fresh.library(),"new session replaces an old host"); fresh.close()
    for pid in hosts(): os.kill(pid,signal.SIGKILL)
    reached(agent.library(),"and after Mars is force quit")
    mover=threading.Thread(target=swap,args=(True,False,1.5)); mover.start(); failures=0; calls=0
    while mover.is_alive(): reached(agent.library(),f"call {calls} during an install"); calls+=1
    mover.join(); reached(agent.library(),"and right after it")
    assert len(agent.ask("tools/list",{})["tools"])==9
    stranger=Agent({**env,"MARS_CLIENT_TOKEN":"wrong"}); swap(True)
    assert stranger.library()["code"]=="MARS_CLIENT_IDENTITY_CHANGED"; stranger.close(); print("ok a wrong credential is still refused after an update")
    # A later version with one more tool. The session must announce it without a restart.
    tools=agent.ask("tools/list",{})["tools"]+[{"name":"future","inputSchema":{"type":"object","properties":{}}}]
    (tmp/"tools.json").write_text(json.dumps(tools)); assert not agent.notes
    app.rename(trash/"Mars last.app"); exe.parent.mkdir(parents=True)
    exe.write_text(f"""#!/bin/sh\ncase "$1" in tools) cat '{tmp}/tools.json';; relay) cat >/dev/null; echo '{{"items":[]}}';; esac\n"""); exe.chmod(0o755)
    assert json.loads(agent.ask("tools/call",{"name":"future","arguments":{}})["content"][0]["text"])=={"items":[]}
    assert agent.notes==["notifications/tools/list_changed"],agent.notes; print("ok new tools appear without a restart")
    agent.close(); print("Agent sessions survived every update.")
finally:
    for pid in hosts(): os.kill(pid,signal.SIGKILL)
    shutil.rmtree(tmp,ignore_errors=True)
