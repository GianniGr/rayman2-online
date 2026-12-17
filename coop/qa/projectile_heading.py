"""Compare initial P2 projectile travel to each native heading, offline.

Run from the kit root on Windows. The focused two-seat route is

    python -B qa/p2_combat_live.py --pirate
    python -B qa/projectile_heading.py buildlogs/evidence/p2-combat-NEW --expect p2 --detail

Use the printed evidence directory in place of p2-combat-NEW. The archived
pre-fix control is buildlogs/evidence/p2-combat-nk6eu12b with --expect p1.
Use --expect-motion for the Water_10 test with inherited shooter velocity.
The launch test is independent of whether the later hit damaged an enemy.
Pass multiple single-visit folders without --expect for exploratory counts.
"""
import argparse
from collections import Counter, defaultdict
import json
import math
from pathlib import Path


MODEL = ("projectiles", "Alw_Projectile_")
ENEMIES = {"pirate_sbire", "crab", "araignee", "piranha", "piranhapeti"}
TOLERANCE = 3.0


def bearing(start, end):
    dx,dy = end[0]-start[0],end[1]-start[1]
    if not math.isfinite(dx) or not math.isfinite(dy) or math.hypot(dx,dy)<.01:
        return None
    return math.degrees(math.atan2(dy,dx)) % 360


def error(a,b):
    return abs((a-b+180)%360-180)


def facing(yaw):
    # The wire encodes the first basis axis, one-based. The native
    # GetPersoSighting function uses negative Y. Compare in the XY plane.
    if not 1<=yaw<=65536:
        raise ValueError("Missing or invalid actor yaw")
    return ((yaw-1)*360/65536 - 90) % 360


def records(folder,pattern):
    path, = folder.glob(pattern)
    with path.open(encoding="ascii") as stream:
        for line in stream:
            if line.strip():
                yield line.split()


def allocations(folder):
    released = {}
    shots = {}
    for row in records(folder,"shot.log"):
        kind,level,t,event,slot,serial,parent,owner,lease,flag,family,model = row
        if kind!="SHOT" or event not in ("ALLOC","RELEASE"):
            raise ValueError("Bad shot record")
        key = level,int(slot),int(serial)
        if event=="RELEASE":
            released[key] = int(t)
        elif owner=="2" and flag=="1" and (family,model)==MODEL:
            if key in shots or int(lease)<=0:
                raise ValueError("Repeated allocation or missing P2 lease")
            shots[key] = int(t),int(lease)
    return shots,released


def trajectories(folder):
    # Pool serials are independent of shot serials. Associate the first
    # recorded position by native slot and frame, then verify the lifetime.
    active,tracks,pending = {},defaultdict(list),[]
    for kind,visit,*v in records(folder,"*.pool.log"):
        if kind=="SPAWN" and tuple(v[2:])==MODEL:
            active[visit,v[0]] = int(v[1])
        elif kind=="PLACE" and (visit,v[0]) in active:
            pending.append(((visit,v[0]),tuple(map(float,v[2:5]))))
        elif kind=="FRAME":
            for key,point in pending:
                tracks[key].append((int(v[0]),point))
            pending.clear()
        elif kind=="END":
            pending.clear()
    result = {}
    for key,track in tracks.items():
        match = active[key],track[0][0]
        if match in result:
            raise ValueError("Repeated pool slot and step, use one visit")
        result[match] = track
    return result


def analyze(folder):
    shots,released = allocations(folder)
    tracks = trajectories(folder)
    keys,targets,controls = {},defaultdict(dict),{}
    for row in records(folder,"*.movement.log"):
        if row[0]=="MOVE1" and row[2]=="2":
            controls[int(row[1])] = row
    for kind,stamp,*v in records(folder,"*.world.log"):
        t = int(stamp)
        if kind=="KEYS":
            if t in keys:
                raise ValueError("Repeated snapshot tick")
            keys[t] = list(map(int,v))
        elif kind=="WORLD":
            for token in v[4:]:
                fields = token.split(",")
                if len(fields)>=9 and fields[1] in ENEMIES:
                    targets[t][fields[0]] = tuple(map(float,fields[6:9]))
    rows = []
    for handle,(t,lease) in shots.items():
        level,slot,serial = handle
        path = tracks.get((slot,t),[])
        if len(path)<2:
            continue  # Some close hits retire in their allocation frame.
        if path[1][0]!=t+1 or (handle in released and path[-1][0]>released[handle]):
            raise ValueError(f"Pool lifetime mismatch at {t}")
        start = path[0][1]
        initial = bearing(start,path[1][1])
        if initial is None:
            continue
        sample = controls[t]
        if sample[4]!=level or int(sample[3])!=lease or int(sample[7])!=keys[t][1]:
            raise ValueError(f"Missing P2 control or lease match at {t}")
        p1,p2 = map(facing,keys[t][4:6])
        # Input pulses can end before the engine allocates the projectile.
        # Inspect the start of the most recent pulse within 20 steps.
        pressed = None
        for step in range(t,t-21,-1):
            entry = controls.get(step)
            if not entry or int(entry[3])!=lease:
                break
            if int(entry[7])&32:
                pressed = int(entry[7])
            elif pressed is not None:
                break
        angles = {uid:bearing(start,p) for uid,p in targets[t].items()}
        near = [uid for uid,yaw in angles.items() if yaw is not None and error(initial,yaw)<=TOLERANCE]
        turns = [bearing(a[1],b[1]) for a,b in zip(path,path[1:]) if b[0]==a[0]+1]
        rows.append(dict(tick=t,slot=slot,serial=serial,level=level,mask=pressed,
                         p1=p1,p2=p2,heading=initial,p1_clip=keys[t][8]>>16,
                         aligns_p1=error(p1,initial)<=TOLERANCE,
                         aligns_p2=error(p2,initial)<=TOLERANCE,
                         target_bearings=near,
                         max_turn=max(error(initial,a) for a in turns if a is not None)))
    return len(shots),rows


def separated(rows):
    # Require widely separated headings. A vector collinear with any
    # observed enemy cannot distinguish free aim from target selection.
    return [r for r in rows if r["mask"] is not None and not r["target_bearings"]
                  and r["p1_clip"]!=125 and error(r["p1"],r["p2"])>=20]


def expect(rows,seat):
    candidates = separated(rows)
    matches = sum(r["aligns_"+seat] for r in candidates)
    if len(candidates)<3 or matches!=len(candidates):
        raise ValueError(f"{seat} alignment {matches}/{len(candidates)}, need three or more and no disagreement")
    print(f"PASS {seat} heading on {matches} launches with separated player headings")


def launch_yaw(yaw, prev, now):
    """Water_10 free shot. Forward speed adds, reverse speed is clamped."""
    dx,dy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    vx,vy = (60*(b-a) for a,b in zip(prev,now))
    forward = 25-min(0,dx*vx+dy*vy)
    return bearing((0,0),(vx+forward*dx,vy+forward*dy))


def expect_motion(folder,rows):
    # Keep the raw facing test separate. Use the same candidate set and
    # compare the projectile against the shooter only, never the closest fit.
    positions = {int(row[1]): tuple(map(float,row[6:8]))
                 for row in records(folder,"*.world.log") if row[0]=="STATE"}
    candidates = separated(rows)
    if len(candidates)<3:
        raise ValueError("Need at least three distinguishable launches")
    errors = []
    for r in candidates:
        t = r["tick"]
        if r["level"]!="Water_10" or t-1 not in positions or t not in positions:
            raise ValueError(f"Missing consecutive Water_10 shooter samples at {t}")
        predicted = launch_yaw(r["p2"],positions[t-1],positions[t])
        if predicted is None or error(predicted,r["heading"])>TOLERANCE:
            raise ValueError(f"P2 launch mismatch at {t}: expected {predicted}, saw {r['heading']}")
        errors.append(error(predicted,r["heading"]))
    print(f"PASS P2 launch velocity on {len(errors)} shots, max error {max(errors):.5f} degrees")


def main():
    parser = argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folders",nargs="+",type=Path)
    parser.add_argument("--detail",action="store_true",help="Print a JSON row per measured launch")
    parser.add_argument("--expect",choices=("p1","p2"),help="Assert the focused two-player route in each folder")
    parser.add_argument("--expect-motion",action="store_true",help="Verify P2 free shots with shooter velocity")
    args = parser.parse_args()
    summary = defaultdict(Counter)
    for folder in args.folders:
        count,rows = analyze(folder)
        print(folder.name,len(rows),"measurable launches of",count,"P2 projectiles")
        for r in rows:
            if args.detail:
                print(json.dumps(r,allow_nan=False))
            group = "clip125" if r["p1_clip"]==125 else "other"
            mask = r["mask"]
            command = "no pulse" if mask is None else ("direction" if mask&15 else "stationary")
            command += "+Ctrl" if mask and mask&64 else ""
            summary[r["level"],group,command].update(
                samples=1,p1=int(r["aligns_p1"]),p2=int(r["aligns_p2"]),
                target_without_p1=int(bool(r["target_bearings"]) and not r["aligns_p1"]),
                turns_over_10=int(r["max_turn"]>10))
        if args.expect:
            expect(rows,args.expect)
        if args.expect_motion:
            expect_motion(folder,rows)
    if not summary:
        raise ValueError("No matching P2 launch vectors")
    for group,counts in sorted(summary.items()):
        print(*group,dict(counts))


if __name__=="__main__":
    main()
