"""Run two Learn_40 shooters against the same purple Lum in a private host.

python -B qa/grapple_pair.py
python -B qa/grapple_pair.py --case p2-first
python -B qa/grapple_pair.py --offline buildlogs/evidence/grapple-pair-NEW

Both shooters receive the existing synthetic ability profile. No collision,
target, release, position or occupancy is injected. A single Lum can only
report one native reflex at a time. Associate swings by slot and shot lease.
"""
import argparse
import asyncio
from collections import defaultdict
from itertools import groupby
import json
import math
from pathlib import Path
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

if __package__:
    from . import grapple_live as g
else:
    import grapple_live as g


CASES = ("p1-first","p2-first","together")
check = g.check


def schedule(case):
    def timeline(delay,wait,aim=9):
        # P1 missed lock-on after 38 running ticks, but acquired it at 33.
        # Leave room for one tick of scheduling jitter at each split.
        run=33 if case=="p1-first" else 34
        return [0]*delay+[9]*run+[25]*13+[aim]*12+[aim|32]*11+[9]*wait+[25]*12+[9]*30
    if case=="together":
        left,right=timeline(0,80),timeline(0,94)
    else:
        # With P1 leading, P2's diagonal at launch faced 97 degrees while
        # the target bore 134. Turn one input sector left for the shot.
        left,right=timeline(0,86),timeline(14,86,1 if case=="p1-first" else 9)
        if case=="p2-first":
            left,right=right,left
    n=max(len(left),len(right))
    left.extend([0]*(n-len(left)))
    right.extend([0]*(n-len(right)))
    return [(len(list(group)),a,b) for (a,b),group in groupby(zip(left,right))]


class Pair(g.Grapple):
    def __init__(self,host,peers):
        self.changed=asyncio.Event()
        super().__init__(host,peers)

    @property
    def inputs(self):
        return self._inputs

    @inputs.setter
    def inputs(self,value):
        self._inputs=value
        self.changed.set()

    async def send(self):
        # Split the local scheduler value before emitting any wire input.
        # Send button edges immediately. A 50 ms heartbeat on its own can
        # miss a short step or add three running ticks before the jump.
        while True:
            self.changed.clear()
            p1,p2=divmod(self.inputs[1],256)
            await asyncio.gather(*(peer.client.send_extended(mask)
                                   for peer,mask in zip(self.peers,(p1,p2,0,0))))
            try:
                await asyncio.wait_for(self.changed.wait(),.05)
            except asyncio.TimeoutError:
                pass


async def capture(folder,case):
    route=schedule(case)
    options=SimpleNamespace(seat=1,watch="73",grapple_unlocked=True,
                            route=[(n,a*256+b) for n,a,b in route])
    # Reuse the isolated temporary campaign and four-peer comparison.
    with patch.object(g,"Grapple",Pair):
        await g.capture(folder,options)
    path=folder/"route.json"
    report=json.loads(path.read_text())
    del report["seat"]
    report.update(case=case,route=route)
    for trial,(_,a,b) in zip(report["trials"],route):
        trial["keys"]=[a,b,0,0]
    path.write_text(json.dumps(report,indent=2))


def read_shots(folder):
    shots={}
    for row in g.records(folder,"shot.log"):
        event=row[3]
        if row[1]!="Learn_40":
            continue
        tick,slot,serial,parent,seat,lease,flag=map(int,[row[2],*row[4:10]])
        if event=="ALLOC" and row[10:]==["projectiles","Alw_Projectile_"]:
            check(flag==1 and seat in (1,2) and seat not in shots and not parent and lease>0,
                  "Expected one direct projectile per shooter")
            shots[seat]=dict(launch=tick,slot=slot,serial=serial,lease=lease)
        elif seat in shots and serial==shots[seat]["serial"]:
            shot=shots[seat]
            check(event=="RELEASE" and slot==shot["slot"] and lease==shot["lease"]
                  and tick>shot["launch"] and "end" not in shot,"Lost projectile lease")
            shot["end"]=tick
    check(set(shots)=={1,2} and all("end" in s for s in shots.values()),
          "Need both projectile lifetimes")
    for field in ("slot","serial","lease"):
        check(shots[1][field]!=shots[2][field],f"Shared projectile {field}")
    return shots


def verify_contacts(folder,shots,tests,edges,reset):
    """Match the single native collider to this trial's two direct shots."""
    g.verify_reset_tail(reset,tests.items(),edges)
    # Only associate rotated collisions with the single native visit whose
    # projectile lifetimes were checked. Older recordings used impact.log.
    impacts=list(folder.glob("*.impact.log"))
    if impacts:
        traces=list(folder.glob("*.trace"))
        check(len(traces)==1 and impacts==[traces[0].with_suffix(".impact.log")],
              "Ambiguous grapple impact trace")
    impact=impacts[0] if impacts else folder/"impact.log"
    check(impact.is_file(),"Missing grapple impact trace")
    writes=set()
    reads=[]
    pending=None
    for row in g.records(folder,impact.name):
        if (row[:2]!=["IMPACT","Learn_40"] or row[3:6]!=["73","9","31"]
                or row[6] not in ("GWRITE","GREAD")):
            continue
        tick,priority,seat,allowed=map(int,[row[2],*row[7:]])
        check(priority==10 and seat in shots,"Unexpected grapple collider source")
        if row[6]=="GWRITE":
            check(allowed==1 and tick==shots[seat]["attached"] and seat not in writes,
                  "Collider write did not match a unique grapple attachment")
            writes.add(seat)
            # Two shots can share one poll. The last writer owns the report.
            pending=seat
        else:
            check(seat==pending and tick>=shots[seat]["attached"],"Unmatched grapple read")
            live=any(s["attached"]<=tick<s["end"] for s in shots.values())
            check(allowed==live and tests.get(tick)==allowed,
                  "Grapple read disagreed with the projectile lifetime or native hit test")
            reads.append((tick,seat,allowed))
            pending=None
    print("Lum 73 collider reads (tick, seat, accepted)",reads)
    check(writes==set(shots) and reads and reads[0][2]==1,
          "Missing projectile contact or initial Lum acknowledgement")
    accepted=[t for t,_,allowed in reads if allowed]
    hits=[t for t,value in tests.items() if value]
    entries=[t for t,uid,k,a,b in edges if (uid,k,a,b)==(73,1,1,2)]
    check(accepted==hits==entries==[reads[0][0]],
          "Expected one accepted Lum contact and matching native transition")
    if pending is not None:
        check(not any(t>reset for t in tests),"Missing read for a queued grapple contact")
        print("No post-reset Lum poll recorded. Pending collider rejection unverified.")


def audit(folder):
    meta=json.loads((folder/"route.json").read_text())
    case=meta["case"]
    check(case in CASES and meta["synthetic_grapple_bit"]==1095,"Expected a private pair trial")
    g.verify_grapple_control(folder)
    shots=read_shots(folder)
    tracks=g.trajectories(folder)
    world=defaultdict(dict)
    anchors,anchor_flags={},{}
    for kind,stamp,*fields in g.records(folder,"*.world.log"):
        t=int(stamp)
        if kind=="WORLD":
            for entry in fields[4:]:
                v=entry.split(",")
                if v[:3]==g.ANCHOR:
                    anchors[t]=tuple(map(float,v[6:9]))
                    anchor_flags[t]=int(v[3])
        elif kind in ("KEYS","OWNERS","LIFE","STATE","EXTRA","SCENE","EGATE"):
            check(t not in world[kind],"Repeated snapshot")
            world[kind][t]=fields
    edges=[tuple(map(int,[r[1],r[3],*r[6:]])) for r in g.records(folder,"*.trace")
           if r[0]=="EDGE" and r[2]=="Learn_40"]
    tests,occupied={},{}
    for r in g.records(folder,"*.trace.ai"):
        if r[0]!="Learn_40" or r[2]!="73":
            continue
        if r[3:5]==["2","eCond_HitByCollider"]:
            check(int(r[1]) not in tests and r[5] in ("0","1"),"Ambiguous Lum hit test")
            tests[int(r[1])]=int(r[5])
        elif r[3:5]==["1","eCond_Equal"]:
            # Lum reflex 2 checks whether the player's action is still 20.
            occupied[int(r[1])]=int(r[5])
    first=min(s["launch"] for s in shots.values())-12
    last=max(s["end"] for s in shots.values())+10
    poses,keys,clips={},{},{}
    for t in range(first,last+1):
        a,b=world["STATE"][t],world["EXTRA"][t]
        check(a[3]=="1" and b[0]=="12","Missing player")
        poses[t]=[tuple(map(float,p)) for p in (a[:3],a[4:7],b[1:4],b[6:9])]
        keys[t]=list(map(int,world["KEYS"][t][:4]))
        clips[t]=[int(x)>>16 for x in world["KEYS"][t][8:12]]
        for i in (0,1):
            check(int(world["OWNERS"][t][i])==shots[i+1]["lease"],"Player lease changed")
        for i in (2,3):
            check(not keys[t][i] and math.dist(poses[first][i],poses[t][i])<.25,
                  f"Idle P{i+1} moved during the paired trial")
        check(all(int(world[k][t][0])==0 for k in ("SCENE","EGATE")),"Interrupted trial")
    applied=set()
    for r in g.records(folder,"*.movement.log"):
        t=int(r[1])
        if r[2]=="2" and first<=t<=last:
            check(t not in applied and r[4]=="Learn_40" and int(r[3])==shots[2]["lease"]
                  and int(r[5])==int(r[7])==keys[t][1],"P2 input mismatch")
            applied.add(t)
    check(len(applied)==last-first+1,"Missing P2 control samples")
    gap=shots[2]["launch"]-shots[1]["launch"]
    check(abs(gap)<=4 if case=="together" else (gap if case=="p1-first" else -gap)>=7,
          f"Native shot timing missed {case} window ({gap})")
    for seat,s in shots.items():
        i=seat-1
        launch,slot,end=s["launch"],s["slot"],s["end"]
        check(any(keys[t][i]&32 for t in range(launch-12,launch+1)),"Missing fire")
        distances={t:math.dist(point,anchors[t]) for t,point in tracks[slot,launch] if t in anchors}
        tick=min(distances,key=distances.get)
        dist=distances[tick]
        check(g.approach(distances,tick,edges,65537+slot),f"P{seat} missed anchor 73 at distance {dist}")
        starts=[t for t,uid,k,a,b in edges if (uid,k,a,b)==(65537+slot,0,2,4) and launch<t<end]
        print(f"P{seat}",s,"nearest Lum 73",round(dist,3),"at",tick,"attach",starts)
        if not starts:
            check(not any(clips[t][i] in (65,66) for t in range(launch,end)),
                  "Swing without a matching projectile")
            continue
        start,=starts
        s["attached"]=start
        check(abs(start-tick)<=2 and (start,65537+slot,0,4,3) in edges,"Unexpected attachment")
        check(30<=end-start<=140 and all(not int(world["LIFE"][t][0])&(1<<i)
              for t in range(start,end+11)),f"P{seat} lost swing")
        swing=range(start+2,end-1)
        check({clips[t][i] for t in swing}-{0}=={65,66} and
              sum(not clips[t][i] for t in swing)<=len(swing)//10 and
              all(clips[t][i] or clips[t-1][i] for t in swing),f"P{seat} lost swing pose")
        low=min(poses[t][i][2] for t in swing)
        before,after=poses[start][i],poses[end][i]
        check(before[2]-low>3 and after[2]-low>5 and math.dist(before[:2],after[:2])>8
              and sum((before[k]-anchors[start][k])*(after[k]-anchors[end][k]) for k in (0,1))<0
              and max(math.dist(poses[t-1][i],poses[t][i]) for t in range(start,end+11))<2,
              f"P{seat} failed continuous swing arc")
        g.verify_release(end,seat,edges,lambda t:keys[t][i],lambda t:clips[t][i],
                         lambda t:poses[t][i][2])
    attached=[s for s in shots.values() if "attached" in s]
    check(attached,"No confirmed attachment")
    begin=min(s["attached"] for s in attached)
    finish=max(s["end"] for s in attached)
    hits={t for t,value in tests.items() if value}
    check(any((t,73,1,1,2) in edges and t in hits for t in range(begin,begin+8)),
          "Anchor did not acknowledge a matching contact")
    resets=[t for t,uid,k,a,b in edges if (uid,k,a,b)==(73,1,2,1) and begin<t<=finish+10]
    print("Anchor hits",sorted(hits),"resets",resets,"final release",finish)
    if len(attached)==1:
        raise RuntimeError("Only one attached. Check the other shot's active material and retry after release before inferring exclusivity.")
    a,b=sorted(attached,key=lambda s:s["end"])
    check(a["end"]-max(a["attached"],b["attached"])>=20 and b["end"]-a["end"]>=8,
          "Insufficient overlap or distinct release windows")
    changes=[(t,anchor_flags[t]) for t in range(a["end"],finish+11)
             if t==a["end"] or anchor_flags[t]!=anchor_flags[t-1]]
    samples={t:v for t,v in occupied.items() if a["end"]<=t<=finish+10}
    print("Lum 73 flags",changes,"occupied predicate",samples)
    check(resets,"No Lum reset observed within 10 ticks of the last release")
    check(min(resets)>=finish-2,"Lum reset before the last shooter released")
    check(any(a["end"]<t<finish and v==1 for t,v in samples.items()),
          "Missing Lum hold between the two releases")
    check(samples.get(min(resets))==0,"Missing native Lum release predicate")
    verify_contacts(folder,shots,tests,edges,min(resets))
    print("PASS",case,"both players swung and released separately. Idle P3 and P4 stayed put.")


async def run(cases):
    root=g.ROOT/"buildlogs/evidence"
    root.mkdir(exist_ok=True,parents=True)
    failed=[]
    for case in cases:
        folder=Path(tempfile.mkdtemp(prefix="grapple-pair-",dir=root))
        print("Evidence",case,folder,flush=True)
        try:
            await capture(folder,case)
            audit(folder)
        except Exception as exc:
            print("FAIL",case,repr(exc),flush=True)
            failed.append(case)
    if failed:
        raise SystemExit("Unverified cases "+", ".join(failed))


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter)
    group=parser.add_mutually_exclusive_group()
    group.add_argument("--case",choices=CASES)
    group.add_argument("--offline",type=Path)
    opt=parser.parse_args()
    if opt.offline:
        audit(opt.offline)
    else:
        asyncio.run(run([opt.case] if opt.case else CASES))
