"""Replay Cask_30 door 35 and both dispenser cycles from a single host visit.

python -B -m world.cask_reuse buildlogs/evidence/barrel-p2-hcwr_xwm
python -B -m world.cask_reuse buildlogs/evidence/barrel-guests-2oem4_nl --guests

The opening positions are host observations. Guest evidence covers barrel
transforms, not local collision geometry or the inactive period.
"""
import math
from pathlib import Path

from qa.switch_live import DIRECTIONS, rows
from world.barrel_route import ROUTE_TARGETS, verify_route
from world.profiles import require


LEVEL = "Cask_30"
DOOR = (-16.5521,-25.4067,17.788)
OUTLET = (-9.82908,-39.8968,21.9511)
BARREL = ROUTE_TARGETS[LEVEL].split(":")


def opening(frames, controls, change):
    """Require both heroes through the doorway before door 35 changes rule."""
    crossings = []
    for seat in (1,2):
        previous = crossed = None
        for t in range(1,change+1):
            f = frames[t]
            door, = [v.split(",") for v in f["WORLD"][4:] if v.startswith("35,")]
            require(door[1:3]==["porte","OLD_porte"] and int(door[3]) & 7 == 6 and
                    math.dist(tuple(map(float,door[6:9])),DOOR)<.01, "Wrong door or frame")
            point = tuple(map(float, f["STATE"][0:3] if seat==1 else f["STATE"][4:7]))
            dx,dy,dz = (a-b for a,b in zip(point,DOOR))
            if previous is None:
                require(dy>4, "Missing approach")
            else:
                require(math.dist(point,previous)<.60, f"P{seat} discontinuity at {t}")
                if previous[1]>DOOR[1]>=point[1]:
                    require(crossed is None, "Repeated doorway crossing")
                    crossed = t
            if abs(dy)<=1.5:
                require(abs(dx)<2.25 and abs(dz)<.5, "Outside door frame")
                if seat==2:
                    command = controls.get(t)
                    require(command and command[0]==int(f["OWNERS"][1]) and
                            command[1]==command[3]==int(f["KEYS"][1]) and
                            command[3] in DIRECTIONS and not command[3] & ~command[2],
                            f"Unconfirmed P2 steering at {t}")
            previous = point
        require(crossed and crossed < change and dy < -1.5, f"P{seat} failed to clear door 35")
        crossings.append(crossed)
    return crossings


def guest_poses(logs, records, retake):
    """Count only unique, matched ticks in the second P2 hold."""
    common = set(range(retake, max(records)+1))
    seats = set()
    for name in ("guest-1","guest-2"):
        commits = list(rows(logs/f"{name}.commit"))
        seat, = {int(r[2]) for r in commits}
        require(seat in (3,4) and seat not in seats and
                all(r[0]=="COMMIT" and r[3:]==[LEVEL,"0"] for r in commits) and
                any(retake<=int(r[1])<=max(records) for r in commits), "Missing independent guest")
        seats.add(seat)
        seen = set()
        for r in rows(logs/f"{name}.carry"):
            t = int(r[1])
            if t < retake or r[2]!="23":
                continue
            require(t in records and r[0]=="CARRY" and r[3:6]==["2",*BARREL[1:]] and
                    math.dist(tuple(map(float,r[6:])),records[t][2])<.0002, f"Bad retake at {t}")
            seen.add(t)
        common &= seen
    require(len(common)>=20, "Insufficient matched P2 retake samples")
    return len(common)


def verify(logs, guests=False):
    trace, = logs.glob("*.trace")
    world, = logs.glob("*.world.log")
    proof = verify_route(logs, LEVEL, BARREL, allow_clean=True)
    native = list(rows(trace))
    require([r for r in native if r[0]=="VISIT"] == [["VISIT","1",LEVEL]], "Ambiguous visit")
    edges = [r for r in native if r[0]=="EDGE" and r[2]==LEVEL]
    door = [r for r in edges if r[3]=="35"]
    require([r[4:] for r in door]==[["20","26","0","1","5"],["20","26","0","5","4"]]
            and door[0][1]=="1", "Unexpected door sequence")
    change = int(door[-1][1])
    events = [r for r in rows(trace.with_suffix(".trace.ai")) if r[0]==LEVEL and r[2]=="23"]
    def calls(node, value="-1", rule="1"):
        return [int(r[1]) for r in events if r[3:]==[rule,node,value]]
    def transitions(channel, before, after):
        key = ["23","15","20",str(channel),str(before),str(after)]
        return [int(r[1]) for r in edges if r[3:]==key]

    start,take,retake = transitions(0,6,4)
    first,second = calls("eProc_ImposeSpeed")
    stores = calls("eProc_DesactivateObject")
    returns = transitions(0,2,7)
    ready = transitions(0,5,6)
    require(transitions(1,6,2)==[start,take,retake] and transitions(0,4,2)==[first+1,second+1]
            and transitions(1,2,1)==[first+1,second+1] and transitions(1,1,5)==[1,*returns]
            and len(returns)==len(stores)==2 and len(ready)==3, "Incomplete dispenser transitions")
    require(change < start < first < stores[0] < returns[0] < ready[1] < take < second <
            stores[1] < returns[1] < ready[2] < retake and
            (take,second)==(proof["take"],proof["release"]), "Disordered carry sequence")
    require(any(ready[2]<=t<retake and retake-t<=60 for t in
                calls("eCond_CollidePersoZDENoWithPersoZDENo","1")), "Missing fresh barrel collision")

    frames, controls, records = {}, {}, {}
    for r in rows(trace.with_suffix(".movement.log")):
        if r[0]=="MOVE1" and r[2]=="2" and r[4]==LEVEL:
            t = int(r[1])
            require(t not in controls, "Duplicate P2 control")
            controls[t] = tuple(int(r[i]) for i in (3,5,6,7))
    names = {"LIFE","STATE","WORLD","OWNERS","KEYS","SCENE"}
    for r in rows(world):
        if r[0] in names:
            t = int(r[1])
            f = frames.setdefault(t,{})
            require(r[0] not in f, "Duplicate frame record")
            f[r[0]] = r[2:]
    last = len(frames)
    clocks = [(int(r[1]),int(r[2]),r[3]) for r in rows(trace.with_suffix(".interaction.log"))
              if r[0]=="LEVEL"]
    require(list(frames)==list(range(1,last+1)) and last>=retake+29 and
            clocks==[(t,t,LEVEL) for t in frames], "Missing or shifted host frames")
    expected = [*range(start,first),*range(take,second),*range(retake,last+1)]
    require(calls("eProc_SetPersoAtModulePosition")==expected, "Missing native module calls")
    if proof["verified_p2_post_copies"] is not None:
        require(calls("BARREL_COPY","1","0")==list(range(start,first)) and
                calls("BARREL_COPY","2","0")==[*range(take,second),*range(retake,last+1)] and
                any(ready[2]<=t<retake for t in calls("BARREL_TOUCH","2","0")),
                "Missing probe confirmation on reused barrel")
    leases = list(map(int,frames[1]["OWNERS"]))
    players = [n for n in leases if n>0]
    require(len(leases)==4 and min(leases[:2])>0 and len(players)==len(set(players)) and
            (not guests or len(players)==4), "Missing independent owner leases")
    for t,f in frames.items():
        require(f.keys()==names and f["OWNERS"]==frames[1]["OWNERS"] and
                f["LIFE"][0]=="0" and f["SCENE"]==["0"] and f["STATE"][3]=="1",
                f"Interrupted party at {t}")
        w = f["WORLD"]
        require(w[3]=="0" and int(w[2])==len(w)-4 and min(map(int,w[:2]))>0, "Incomplete WORLD")
        item, = [v.split(",") for v in w[4:] if v.startswith("23,")]
        require(item[:3]==BARREL and len(item) in (9,10), "Wrong barrel")
        flags, tag = int(item[3]) & 7, int(item[9]) if len(item)==10 else 0
        pos = tuple(map(float,item[6:9]))
        require(all(math.isfinite(v) for v in pos), f"Invalid barrel transform at {t}")
        stored = any(a<=t<b for a,b in zip(stores,returns))
        carrier = 1 if start<=t<first else 2 if take<=t<second or t>=retake else 0
        expected_tag = carrier*16 if carrier else 128 if t>=first else 0
        require(flags==(0 if stored else 6) and tag==expected_tag, f"Wrong carrier or storage at {t}")
        if carrier:
            point = f["STATE"][0:3] if carrier==1 else f["STATE"][4:7]
            require(math.dist(tuple(map(float,point)),pos)<3, f"Detached barrel at {t}")
        if t in returns:
            require(math.dist(pos,OUTLET)<.01, "Unexpected generator outlet")
        records[t] = flags,tag,pos
    require(any(frames[t]["KEYS"][:2]==["32","0"] for t in range(max(start,first-60),first)),
            "Missing P1 throw input")
    return dict(players=len(players), crossings=opening(frames,controls,change), door_rule_change=change,
                releases=[first,second], storage=stores, returns=returns, takes=[start,take,retake],
                second_p2_hold=last-retake+1, guest_retake_ticks=guest_poses(logs,records,retake) if guests else None)


if __name__=="__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs",type=Path)
    parser.add_argument("--guests",action="store_true")
    args = parser.parse_args()
    print(verify(args.logs,args.guests))
