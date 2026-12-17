"""Offline check of the first Water_10 piranha hazard with a paired guest.

python -B qa/water_hazard.py buildlogs/evidence/ability-vrhd9h9o
python -B qa/water_hazard.py --trial buildlogs/evidence/ability-NEW

The original recording must fail for P2, P3 and P4. A guest who crosses
without entering the death animation and spectator state is a regression.
This tests the opening encounter only. It cannot certify swimming.
"""
import argparse
import json
import math
from pathlib import Path

if __package__:
    from .controls_live import check
    from .projectile_heading import records
else:
    from controls_live import check
    from projectile_heading import records


SCHOOL=["41","piranhapeti","MIC_BancDePiran"]
ORIGIN=(-136.913,-240.892,-77.8085)


def read_frames(folder,first,last,trial):
    channels={"STATE","EXTRA","WORLD","KEYS","LIFE","OWNERS"}
    if trial:
        channels.add("CELLS")
    frames={}
    for kind,t,*fields in records(folder,"*.world.log"):
        t=int(t)
        if first<=t<=last and kind in channels:
            frame=frames.setdefault(t,{})
            check(kind not in frame,f"Duplicate {kind} at {t}")
            frame[kind]=fields
    check(all(channels==frames.get(t,{}).keys() for t in range(first,last+1)),
          "Incomplete host route")
    owners=frames[first]["OWNERS"]
    check(len(owners)==len(set(owners))==4 and "0" not in owners,"Expected four distinct owners")
    for t,frame in frames.items():
        extra,state,world=frame["EXTRA"],frame["STATE"],frame["WORLD"]
        check(frame["OWNERS"]==owners and state[3]=="1" and int(extra[0])&12==12,
              f"Lost player or changed owner at {t}")
        frame["xyz"]=[tuple(map(float,p)) for p in (state[:3],state[4:7],extra[1:4],extra[6:9])]
        check(all(math.isfinite(x) for p in frame["xyz"] for x in p),f"Invalid pose at {t}")
        frame["hp"]=list(map(int,world[:2]+[extra[4],extra[9]]))
        frame["dead"]=int(frame["LIFE"][0])
    return frames


def check_trial(frames,edges,events,exposures,lead):
    """Correlate per-hero SCHOOL events with the independent host recording."""
    check(events,"Missing SCHOOL trial events")
    check(not any((uid,family,model,kind,old,new)==(41,25,34,0,2,3) or
                  (uid==1 and kind==0 and new in (10,11) and lead-12<=t<=lead+30)
                  for t,uid,family,model,kind,old,new in edges),
          "Solo piranha branch entered during trial")
    check(any((t,1,0,0,0,37,15) in edges and (t,1,0,0,0,15,22) in edges
              for t in range(lead,lead+30)),"Missing direct P1 damage and death behavior")
    # Hero damage can touch the shared World[42] power bits 962 and 963.
    # This fresh-profile comparison expects no change to either bit.
    check(len({int(f["CELLS"][30])&6 for f in frames.values()})==1,
          "World power bits changed in the water trial")
    expected={}
    for seat,t,dead,clip in exposures:
        expected.setdefault(seat,[]).append((t,dead,clip))
    check(set(events)==set(expected),"Unexpected or missing SCHOOL victim")
    for seat,approaches in expected.items():
        rows=events[seat]
        check(len(rows)==3*len(approaches),f"P{seat} missing or repeated SCHOOL events")
        for i,(crossing,death,clip) in enumerate(approaches):
            part=rows[3*i:3*i+3]
            check([name for _,name in part]==["HIT","CAMERA","CLEAR"],
                  f"P{seat} unexpected SCHOOL event order")
            hit,camera,clear=[tick for tick,_ in part]
            check(crossing-1<=hit<=crossing+8 and hit<=camera<death and
                  abs(camera-clip)<=4 and clear==death,
                  f"P{seat} SCHOOL events disagree with host route")
            print(f"P{seat} trial hit",hit,"camera guard",camera,"cleared",clear)


def audit(folder,trial=False,report=None):
    # A live check runs before ability.json is persisted. Re-reading a stale
    # verdict would mask failed measurements, so always rebuild from logs.
    meta=report if report is not None else json.loads((folder/"ability.json").read_text())
    preset=meta.get("hazard") is True
    trial=trial or preset
    paired=meta.get("pair_p1")
    check(meta.get("level")=="Water_10" and paired in (2,3,4) and meta.get("trials") and
          not any(meta.get(k) for k in ("safe_return","natural_return","swim_opening")),
          "Expected a paired Water_10 route")
    a,b=meta["trials"][0]["start"],meta["trials"][-1]["end"]
    check(0<a<b,"Invalid paired route bounds")
    trace=list(records(folder,"*.trace"))
    check([r for r in trace if r[0]=="VISIT"]==[["VISIT","1","Water_10"]],
          "Expected a single Water_10 visit")
    levels=[(int(r[1]),int(r[2])) for r in records(folder,"*.interaction.log")
            if r[0]=="LEVEL" and r[3]=="Water_10" and a<=int(r[1])<=b]
    check(levels==[(t,t) for t in range(a,b+1)],"Missing or misaligned native ticks")
    frames=read_frames(folder,a,b,trial)
    world=frames[a]["WORLD"]
    actor=[x.split(",") for x in world[4:] if x.split(",")[:3]==SCHOOL]
    check(world[3]=="0" and len(actor)==1 and
          math.dist(tuple(map(float,actor[0][6:9])),ORIGIN)<.01,"Missing initial piranha school")
    # AI1 stores the initial Z minus 0.5. AI2 moves the school and replaces
    # this cell with a timer, so later positions cannot define the surface.
    surface=float(actor[0][8])-.5
    edges=[(int(r[1]),*map(int,r[3:9])) for r in trace if r[0]=="EDGE" and r[2]=="Water_10"]
    deaths,events=set(),{}
    for row in records(folder,"*.life.log"):
        if row[0]=="DEATH":
            deaths.add((int(row[1])+1,int(row[2])))
        elif row[0]=="SCHOOL":
            _,tick,seat,name,clip=row
            check(0<=int(clip)<=65535,"Invalid SCHOOL animation")
            events.setdefault(int(seat),[]).append((int(tick),name))
    crossings,exposures={},[]
    for i in range(4):
        bit=1<<i
        # A sustained descent in the opening pool is unambiguous. Ignore
        # one-frame dips and later sectors at a different water level.
        for t in range(a+1,b-6):
            before,point=frames[t-1]["xyz"][i],frames[t]["xyz"][i]
            if (before[2]>=surface>point[2] and math.dist(point[:2],ORIGIN[:2])<=12 and
                not frames[t]["dead"]&bit and
                all(frames[s]["xyz"][i][2]<surface for s in range(t,t+8))):
                check(math.dist(point,before)<2,f"P{i+1} discontinuous crossing")
                crossings.setdefault(i+1,t)
                exposures.append((i+1,t))
    print("School 41 initial threshold",surface,"first crossings",crossings)
    if preset:
        check(paired==4 and set(crossings)=={1,2,4},"Expected exposure for exactly P1, P2 and P4")
        dry=frames[a]["xyz"][2]
        check(all(f["KEYS"][2]=="0" and not f["dead"]&4 and f["hp"][2]>0 and
                  math.dist(f["xyz"][2],dry)<.25 and f["xyz"][2][2]>surface
                  for f in frames.values()),"Expected a stationary, living P3 above the water")
    check(1 in crossings and paired in crossings,"Missing paired threshold crossings")
    lead,guest=crossings[1],crossings[paired]
    first=min(lead,guest)
    check(abs(lead-guest)<=12 and first>=a+8 and
          all(frames[t]["KEYS"][0]==frames[t]["KEYS"][paired-1]!="0" and
              math.dist(frames[t]["xyz"][0],frames[t]["xyz"][paired-1])<1
              for t in range(first-8,first)), "Missing matched approach before exposure")
    triggers=[t for t,*edge in edges if edge==[41,25,34,0,2,3] and lead-12<=t<=lead+20]
    if not trial:
        check(not events and triggers and
              any((t,1,0,0,0,37,10) in edges and (t,1,0,0,0,10,11) in edges
                  for t in range(lead,lead+21)) and
              any((t,1,0,0,0,15,22) in edges for t in range(lead,lead+30)),
              "Missing school activation or native P1 death behavior")
    failures,verified=[],[]
    for seat,t in exposures:
        i,bit=seat-1,1<<(seat-1)
        # The P1 control changes to clip 143 five ticks after crossing
        # and dies 109 ticks after crossing. Allow for the native AI cadence.
        end=min(b,t+145)
        dead=next((s for s in range(t,end+1) if frames[s]["dead"]&bit),None)
        clip=[s for s in range(t,dead or end+1) if int(frames[s]["KEYS"][8+i])>>16==143]
        low=min(frames[s]["xyz"][i][2] for s in range(t,dead or b+1))
        print(f"P{seat} at {t} clip 143 ticks",len(clip),"death",dead,"lowest Z",round(low,3))
        if not (dead and dead+5<=b and (dead,bit) in deaths and frames[dead-1]["hp"][i]>0 and
                all(frames[s]["dead"]&bit and frames[s]["hp"][i]==0 for s in range(dead,dead+6))
                and len(clip)>=30 and clip[0]<=t+30 and low>surface-4):
            failures.append(f"P{seat} at {t}")
        else:
            verified.append((seat,t,dead,clip[0]))
    check(not failures,"Missing timely piranha death for "+", ".join(failures))
    if trial:
        check_trial(frames,edges,events,verified,lead)
    print("PASS native piranha death for every exposed seat in the paired opening")
    return crossings


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder",type=Path)
    parser.add_argument("--trial",action="store_true",help="Require per-seat hazard diagnostics on an exploratory route")
    args=parser.parse_args()
    audit(args.folder,args.trial)
