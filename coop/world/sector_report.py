"""Replay a single Bast_22 trace. Compare actor 21 and players across hierarchy updates."""
import argparse
import math
from pathlib import Path
from typing import NamedTuple

from world.barrel_route import ROUTE_TARGETS, observe_route
from qa.switch_live import rows
from world.profiles import require


class Hero(NamedTuple):
    sector: int
    geometric: int
    dynamics: int


class Actor(NamedTuple):
    root: int
    sector: int
    flags: int
    main_relation: int
    p2_relation: int


class Sample(NamedTuple):
    tick: int
    phase: int
    main: int
    heroes: tuple
    actors: dict


def parse(line):
    fields = line.split()
    require(len(fields)>=8 and fields[0]=="AREAS","Bad sector record")
    tick,phase,main = map(int,fields[1:4])
    require(tick>0 and phase in (0,1,2), "Bad sector tick or phase")
    heroes = []
    for token in fields[4:8]:
        h = tuple(map(int,token.split(",")))
        require(len(h)==3 and h[2] in range(4),"Bad player sector")
        heroes.append(Hero(*h))
    actors = {}
    for token in fields[8:]:
        uid,*values = map(int,token.split(","))
        require(uid in (20,21,48,60) and uid not in actors and len(values)==5,
                "Unknown, duplicate or incomplete actor")
        obj = Actor(*values)
        require(obj.root in (0,1) and obj.main_relation in range(3) and obj.p2_relation in range(3),
                "Unexpected hierarchy or activity relation")
        actors[uid] = obj
    return Sample(tick,phase,main,tuple(heroes),actors)


def samples(path):
    last = (0,-1)
    with path.open(encoding="ascii") as stream:
        for line in stream:
            row = parse(line)
            require((row.tick,row.phase)>last,"Repeated or unordered sector samples")
            last = (row.tick,row.phase)
            yield row


def changes(path, start, end):
    """Keep ordered state changes, including changes within one frame."""
    previous = None
    for row in samples(path):
        if start<=row.tick<=end and row[2:] != previous:
            yield row
            previous = row[2:]


def stages(path):
    """Require the native inactive, adjacent and local stages in this order."""
    found = {}
    for row in samples(path):
        if row.phase!=2 or row.tick<900:
            continue
        one,two,three,four = row.heroes
        if not any(h.sector for h in row.heroes):
            break  # Owner leases close during orderly shutdown.
        require(row.main==6 and one==three==four==Hero(6,6,1),
                f"Idle player lost the checkpoint floor at {row.tick}")
        checkpoint = row.actors.get(60)
        require(checkpoint and not checkpoint.root and checkpoint.flags & 4 and checkpoint.main_relation==1,
                f"Missing checkpoint activity at {row.tick}")
        pair = [row.actors.get(i) for i in (20,21)]
        require(all(obj and obj.sector==2 and obj.main_relation==0 for obj in pair),
                f"Missing barrel pair or unexpected main-sector overlap at {row.tick}")
        outside = all(obj.root and obj.flags & 2 and not obj.flags & 4 and not obj.p2_relation for obj in pair)
        if outside and "adjacent" not in found:
            found.setdefault("inactive",row.tick)
        active = all(not obj.root and obj.flags & 4 for obj in pair)
        if active and two.sector==two.geometric==9 and all(obj.p2_relation==2 for obj in pair):
            found.setdefault("adjacent",row.tick)
        if active and two==Hero(2,2,1) and all(obj.p2_relation==1 for obj in pair):
            found.setdefault("local",row.tick)
        if "adjacent" in found:
            require(active, f"Barrel pair became inactive during approach at {row.tick}")
        if "local" in found:
            require(two.sector==two.geometric==2,f"P2 left the dispenser sector at {row.tick}")
            found["end"] = row.tick
    require("inactive" in found,"Missing inactive barrel pair before the lower tunnel")
    require("adjacent" in found,"P2's neighboring sector did not activate generator 20 and barrel 21")
    require("local" in found,"Missing grounded P2 and active barrel pair in sector 2")
    require(found["inactive"]<found["adjacent"]<found["local"]<found["end"],
            "Incomplete or out-of-order sector transition")
    return found


def live_pair(world):
    require(len(world)>=4 and world[3]=="0" and world[2]==str(len(world)-4), "Incomplete WORLD")
    expected = {"20":["Cage","SUN_Tono_Genera"],"21":["tonneau_boum","BNT_TonneauFuse"]}
    pair = {}
    for token in world[4:]:
        r = token.split(",")
        if r[0] in expected:
            require(r[0] not in pair and len(r) in (9,10) and r[1:3]==expected[r[0]],
                    "Duplicate or mismatched dispenser actor")
            pair[r[0]]=r
    return pair


def verify_union(logs):
    path, = logs.glob("*.interaction.log.sectors")
    visit = stages(path)
    world, = logs.glob("*.world.log")
    wire = {}
    for r in rows(path.with_suffix("")):
        if r[0]=="LEVEL":
            require(r[3]=="Bast_22" and int(r[2]) not in wire,"Ambiguous Bast_22 visit")
            wire[int(r[2])] = int(r[1])
    frames = {}
    for kind,t,*fields in rows(world):
        if kind in ("LIFE","STATE","EXTRA","OWNERS","KEYS","WORLD"):
            frame = frames.setdefault(int(t),{})
            require(kind not in frame,"Repeated host record")
            frame[kind] = fields
    leases = previous = origin = None
    length = longest = 0
    closest = math.inf
    for t in range(visit["inactive"],visit["end"]+1):
        w = wire.get(t)
        frame = frames.get(w,{})
        require(len(frame)==6 and (previous is None or w==previous+1),f"Missing host data at {t}")
        previous = w
        owners = tuple(map(int,frame["OWNERS"]))
        if leases is None:
            leases = owners
        require(leases==owners and len(set(owners))==len(owners)==4 and min(owners)>0 and frame["LIFE"][0]=="0",
                f"Missing live four-player roster at {t}")
        state,extra,keys = frame["STATE"],frame["EXTRA"],frame["KEYS"]
        require(state[3]=="1" and extra[0]=="12" and keys[0]==keys[2]==keys[3]=="0",
                f"Missing players or unexpected spectator inputs at {t}")
        idle = [tuple(map(float,p)) for p in (state[:3],extra[1:4],extra[6:9])]
        if origin is None:
            origin = idle
        require(all(math.dist(p,q)<.1 for p,q in zip(origin,idle)),f"Idle player moved at {t}")
        pair = live_pair(frame["WORLD"])
        if t==visit["inactive"]:
            require(not pair,"Inactive actors already published on entry")
        if t>=visit["adjacent"]:
            require(len(pair)==2 and all(int(a[3]) & 4 for a in pair.values()),
                    f"Missing active generator or barrel on wire at {t}")
        if t>=visit["local"]:
            barrel = pair["21"]
            require(len(barrel)==9 or int(barrel[9])>>4 in (0,8),"Unexpected barrel owner during free approach")
            distance = math.dist(tuple(map(float,state[4:7])),tuple(map(float,barrel[6:9])))
            closest = min(closest,distance)
            length = length+1 if distance<3 else 0
            longest = max(longest,length)
    require(longest>=15,"P2 did not stay within three units of live barrel 21 for a full sample interval")
    return dict(**visit,nearest=round(closest,3),under_three=longest)


def describe(row):
    relation = ("outside","self","neighbor")
    stage = ("before","after","world")[row.phase]
    parts = [f"t={row.tick} {stage} main={row.main}"]
    for i,hero in enumerate(row.heroes,1):
        state = ("air","floor","hang","floor+hang")[hero.dynamics]
        if not hero.sector and not hero.geometric:
            state = "absent"
        parts.append(f"P{i}={hero.sector}/{hero.geometric}/{state}")
    for uid in (20,21,48,60):
        obj = row.actors.get(uid)
        if not obj:
            parts.append(f"id{uid}=unlisted")
            continue
        root = "inactive" if obj.root else "dynamic"
        parts.append(f"id{uid}={root}/{obj.sector}/0x{obj.flags:x}/"
                     f"{relation[obj.main_relation]}/{relation[obj.p2_relation]}")
    return " ".join(parts)


if __name__=="__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("logs",type=Path)
    cli.add_argument("--start",type=int,default=1)
    cli.add_argument("--end",type=int,default=2**32-1)
    cli.add_argument("--verify-union",action="store_true",help="Verify the full four-seat tunnel route")
    args = cli.parse_args()
    if args.verify_union:
        if args.start!=1 or args.end!=2**32-1:
            cli.error("--verify-union uses the entire visit")
        try:
            result = verify_union(args.logs)
        except ValueError as exc:
            raise SystemExit(f"NO VERIFIED SECTOR UNION: {exc}") from exc
        print("PASS four-seat native sector activation and live barrel range",result)
        raise SystemExit(0)
    path, = args.logs.glob("*.interaction.log.sectors")
    timeline = list(changes(path,args.start,args.end))
    require(timeline,"No sector samples in requested interval")
    print("Bast_22 observations. Pn=actual/geometric/dynamics. "
          "id=hierarchy/sector/misc/main relation/P2 relation.")
    for row in timeline:
        print(describe(row))
    print("Whole visit",observe_route(args.logs,"Bast_22",ROUTE_TARGETS["Bast_22"].split(":")))
