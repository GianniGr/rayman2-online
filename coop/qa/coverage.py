"""Sample actor families at map entry. This does not simulate full campaign play."""
import os, sys, json, tempfile, subprocess, hashlib, argparse
from pathlib import Path
root=Path(__file__).resolve().parents[1]
os.chdir(root)
sys.path.insert(0,str(root))
from net.campaign import installed_levels, validated_entry
from campaign.survey import entry_batches, snapshots, verify_scene_batch
from net.host import engine_trace
from campaign.compile_events import parse_trace, worksheet, COLUMNS
import csv
game=Path(json.loads(Path("patched/local.json").read_text(encoding="utf-8-sig"))["gog"]).parent
maps=list(installed_levels(game/"Data/World/Levels"))
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--levels",nargs="+",choices=maps,metavar="LEVEL",
                    help="Run a single ordered diagnostic batch without retrying failures")
parser.add_argument("--frames",type=int,default=60,
                    help="Frames per diagnostic level. Defaults to 60 for the entry survey")
parser.add_argument("--rules",type=Path,help="Reviewed event file for a separate diagnostic replay")
parser.add_argument("--isolated",action="store_true",help="Give each diagnostic map a fresh process for native exits")
parser.add_argument("--press",choices=["ESC","ENTER","SPACE","0x1E","0x1D"],
                    help="Simulate a single five-frame skip attempt")
parser.add_argument("--press-at",type=int,help="First diagnostic frame to press the key, default 120")
parser.add_argument("--watch",type=int,metavar="ID",help="Trace a single native controller during an isolated diagnostic")
parser.add_argument("--entry",type=int,nargs="+",metavar="VALUE",
                    help="Replay three native entry bytes, optionally followed by submap and entry")
args=parser.parse_args()
if args.watch is not None and not (1<=args.watch<=65536 and args.isolated and args.levels and len(args.levels)==1):
    parser.error("Use --watch with a positive actor ID and one isolated level")
if args.entry:
    if not args.levels or len(args.levels)!=1:
        parser.error("Choose one diagnostic map when reproducing an entry")
    try:
        validated_entry(args.entry)
    except ValueError as exc:
        parser.error(str(exc))
if not 1<=args.frames<=18000 or (args.levels and not args.isolated and args.frames*len(args.levels)>18000):
    parser.error("Choose between 1 and 18000 total diagnostic frames")
if not args.levels and (args.frames!=60 or args.rules or args.isolated or args.press):
    parser.error("Specify --levels for a diagnostic run")
if args.press_at is not None and not args.press:
    parser.error("--press-at requires --press")
if args.press_at is None: args.press_at=120
if args.press and (args.press_at<1 or args.frames<args.press_at+5 or (not args.isolated and len(args.levels)>1)):
    parser.error("Allow five input frames and one following frame in each isolated diagnostic")
if args.rules:
    args.rules=args.rules.resolve(strict=True)
    if not args.rules.is_file() or not args.rules.stat().st_size:
        parser.error("Expected a nonempty rules file")
if args.levels:
    if len(set(args.levels))!=len(args.levels) or len(args.levels)>23:
        parser.error("Choose up to 23 distinct levels")
    maps=args.levels
exe=Path("patched/build/Release/Rayman2.exe")
evidence=root/"buildlogs"/"evidence"
evidence.mkdir(parents=True,exist_ok=True)
out=Path(tempfile.mkdtemp(prefix="survey-",dir=evidence))
if not maps: raise RuntimeError("No campaign levels found")
print(out,flush=True)
canonical={m.casefold():m for m in maps}
rows={}
actors={}
visits={}
traces={}
errors=[]
runs=[]
def sample(levels):
    d=Path(tempfile.mkdtemp(dir=out))
    controls=d/"input.txt"
    controls.write_text(f"{args.press_at} {args.press_at+4} {args.press}\n" if args.press else "",encoding="ascii")
    env={k:v for k,v in os.environ.items() if not k.startswith(("OSO_","R2_REGRESS_"))}
    env.update(OSO_DIR=str(d),OSO_CAMPAIGN="1",OSO_MAP_LOG="1")
    if args.levels:
        env["OSO_DIAG"]="1"
    if args.entry:
        env["OSO_ENTRY"]=" ".join(map(str,args.entry))
    if args.watch is not None:
        env["OSO_AI_WATCH"]=str(args.watch)
    trace=engine_trace(env,d,levels[0],args.rules,out)
    timeout=max(75,args.frames*len(levels)//40)
    run=subprocess.run([sys.executable,"-B","runtime.py","patched",str(exe),str(d/"frames"),"--dx6","--level",",".join(levels),"--input",str(controls),"--frames",str(args.frames),"--timeout",str(timeout)],env=env)
    run_info=dict(requested=levels,directory=d.name,trace=trace.name,exit=run.returncode,
                  frames_per_level=args.frames,watch=args.watch,boundaries=[],entry=args.entry,press=args.press,press_at=args.press_at if args.press else None)
    runs.append(run_info)
    if (d/"campaign-rules-error.txt").exists():
        errors.append([trace.name,"engine rejected rules"])
    raw=trace.read_bytes()
    if raw:
        try:
            for visit in parse_trace(raw):
                name=canonical.get(visit["level"].casefold(),visit["level"])
                visits[name]=visits.get(name,0)+len(visit["rows"])
                if visit["boundary"]:
                    run_info["boundaries"].append(visit["boundary"])
                    print("Native boundary",name,visit["boundary"],flush=True)
            traces[hashlib.sha256(raw).hexdigest()]=raw
        except ValueError as exc:
            errors.append([trace.name,str(exc)])
    if run.returncode:
        errors.append([trace.name,"engine exit "+str(run.returncode)])
        if (d/"frames").exists():
            markers=[s for s in (d/"frames").read_text(errors="replace").splitlines() if s.startswith("# level ")]
            run_info["last_request"]=markers[-1][8:] if markers else None
    if not (d/"maps.txt").exists() or not (d/"world.txt").exists():return []
    names={int(line.split()[0]):canonical.get(line.split()[1].casefold(),line.split()[1]) for line in (d/"maps.txt").read_text().splitlines() if len(line.split())==2}
    run_info["entered"]=list(names.values())
    if run.returncode:
        print("Failed batch",run_info,flush=True)
    with (d/"world.txt").open("rb") as stream:
        observe(stream,names,levels)
    if args.rules:
        try:
            with (d/"world.txt").open("rb") as stream:
                run_info["scene_stream"]=verify_scene_batch(parse_trace(raw),names,stream)
            print("Scene snapshots",run_info["scene_stream"],flush=True)
        except ValueError as exc:
            errors.append([trace.name,"scene stream: "+str(exc)])
    print("sampled",len(rows),"return",run.returncode,flush=True)
    return list(names.values())

def observe(stream,names,levels):
    for cur,t,paired,fields in snapshots(stream,names):
        if cur not in levels:continue
        row=rows.setdefault(cur,dict(frames=0,paired=0,truncated=0,families={}))
        row["paired"]+=int(paired)
        row["frames"]+=1
        row["truncated"]+=int(fields[5])
        for entity in fields[6:]:
            uid,family,model,flags,hp,maximum,*_=entity.decode("ascii").split(",")
            key=(cur,int(uid),family,model)
            actor=actors.setdefault(key,[t,t,0,int(hp),int(hp),int(maximum),set()])
            actor[1]=t
            actor[2]+=1
            actor[3]=min(actor[3],int(hp))
            actor[4]=max(actor[4],int(hp))
            actor[5]=max(actor[5],int(maximum))
            actor[6].add(int(flags))
            models=row["families"].setdefault(family,[])
            if model not in models: models.append(model)
for batch in ([[m] for m in maps] if args.isolated else [maps] if args.levels else entry_batches(maps)):
    seen=sample(batch)
    missing=[m for m in batch if m not in seen]
    if missing and seen and not args.levels:
        sample(missing)
summary=dict(requested=len(maps),observed=len(rows),missing=[m for m in maps if m not in rows],both=sum(r["paired"]>0 for r in rows.values()),partial=sum(r["truncated"]>0 for r in rows.values()))
for fam in ["Lums","Cage","pirate_sbire","garde_tfeu","crab"]:
    summary[fam]=sum(fam in r["families"] for r in rows.values())
summary.update(traced=sum(bool(visits.get(m)) for m in maps),untraced=[m for m in maps if not visits.get(m)],
               unpaired=[m for m in maps if not rows.get(m,{}).get("paired")],
               behavior_edges=sum(visits.values()),trace_errors=errors)
with (out/"actors.csv").open("x",encoding="ascii",newline="") as stream:
    writer=csv.writer(stream)
    writer.writerow(["level","id","family","model","first_tick","last_tick","samples",
                     "lowest_hp","highest_hp","highest_maximum","observed_flags"])
    for key,actor in sorted(actors.items()):
        writer.writerow([*key,*actor[:6]," ".join(map(str,sorted(actor[6])))])
summary["actor_signatures"]=len(actors)
with (out/"review.csv").open("x",encoding="ascii",newline="") as stream:
    writer=csv.writer(stream)
    writer.writerow(COLUMNS)
    writer.writerows(worksheet(list(traces.values())))
print("Entry survey only",summary,flush=True)
(out/"coverage.json").write_text(json.dumps(dict(summary=summary,sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),maps=rows,runs=runs),indent=2))
report=(out if args.levels else root/"buildlogs")/"survey-summary.txt"
report.write_text(
    json.dumps(dict(evidence=str(out),summary=summary,edges_by_level=visits,runs=runs),indent=2),encoding="utf-8")
if errors or summary["missing"] or summary["untraced"] or summary["unpaired"] or summary["partial"]:
    raise SystemExit("Some map entries could not be verified. See "+str(report))
