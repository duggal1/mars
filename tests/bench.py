"""On-device opt-in measurements. Writes real files to the Mars library."""
import argparse, json, math, os, pathlib, platform, subprocess, time
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("test",choices=["burst","record","list","index","play"])
p.add_argument("--count",default=15,type=int)
p.add_argument("--source",action="append",default=[])
p.add_argument("--id",help="Existing Mars library ID for play/index")
p.add_argument("--runs",type=int,default=1)
p.add_argument("--deadline-ms",default=2000,type=int)
p.add_argument("--exe",default="mars")
args=p.parse_args()
if not (0<args.count<=1000 and 1<=args.runs<=1000):p.error("count and runs must be 1..1000")
if args.test in ("index","play") and not args.id:p.error("use --id")
if args.test=="record" and len(set(args.source))!=len(args.source):p.error("Distinct sources required")
def rpc(name,**params):
    result=subprocess.run([args.exe,name,json.dumps(params)],text=True,capture_output=True,timeout=600)
    if result.returncode:raise ValueError(result.stderr[:300])
    return json.loads(result.stdout)
def trial():
    t=time.monotonic()
    if args.test=="burst":
        out=rpc("capture",count=args.count,sources=args.source,deadline_ms=args.deadline_ms,show=False)
    elif args.test=="list":out=rpc("library",limit=1)
    elif args.test=="play":out=rpc("present",action="play",id=args.id)
    else:
        job=rpc("record",seconds=4,sources=args.source,show=False) if args.test=="record" else rpc("inspect",mode="index",id=args.id)
        while True:
            if time.monotonic()-t>600:raise TimeoutError("job deadline")
            out=rpc("job",action="status",id=job["id"])
            if out["state"]!="running":break
            time.sleep(.025)
    ms=(time.monotonic()-t)*1000
    result=dict(elapsed_ms=round(ms,3),last_service_ms=out.get('service_ms'))
    if args.test in ("record","burst"):
        items=out["items"]
        # Validation after the timed window.
        valid=sum(pathlib.Path(i["path"]).is_file() and pathlib.Path(i["path"]).stat().st_size>0 for i in items)
        result.update(files=valid,requested=out["requested"],drops=out["dropped"],partial=out["partial"],errors=out["errors"])
        if args.test=="record":
            result["playable"]=sum(bool(i["playable"]) for i in items)
            result["seconds"]=[i["seconds"] for i in items]
            pts=[i["start_pts"] for i in items]
            result["skew_ms"]=1000*(max(pts)-min(pts)) if pts else None
            result["all_playable_in_5s"]=valid==out["requested"]==result["playable"] and all(abs(x-4)<1/60 for x in result["seconds"]) and ms<5000
        else:
            result["native_sizes"]=sorted(set((i["width"],i["height"]) for i in items))
            result["distinct_source_times"]=len({(i["source"],i["timestamp"]) for i in items})
            result["under_1s"]=valid==out["requested"]==result["distinct_source_times"] and ms<1000
    if args.test=="index":result.update(frames=out["frames"],complete=out["video_complete"],audio_seconds=out["audio_seconds"])
    return result
print(json.dumps(dict(system=platform.platform(),mode=args.test,note="Includes CLI, approvals and polling. Play measures dispatch, not first presentation.")),flush=True)
samples=[]
for i in range(args.runs):
    try:
        r=trial();samples.append(r["elapsed_ms"])
    except Exception as e:r={"error":str(e)}
    print(json.dumps(r),flush=True)
samples.sort()
if samples:
    print(json.dumps(dict(p50_ms=samples[math.ceil(.50*len(samples))-1],p95_ms=samples[math.ceil(.95*len(samples))-1],failures=args.runs-len(samples))))
