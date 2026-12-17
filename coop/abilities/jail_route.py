"""Read-only Jail_20 route checks. Run from the kit root.

python -B -m abilities.jail_route --definitions buildlogs/evidence/story-xo3gm29t
python -B -m abilities.jail_route --require-exit buildlogs/evidence/story-NEW
python -B -m abilities.jail_route --slide buildlogs/evidence/traversal-NEW
python -B -m abilities.jail_route --require-party buildlogs/evidence/traversal-NEW

The definitions describe this PC version. A trace proves event order only.
It does not prove which seat opened the grille or that every client arrived.
"""
import argparse
import json
import math
from pathlib import Path
import struct

from qa.grapple_script import ROOT, matches, read_level, require


def definitions(levels):
    key = "Jail_20/Jail_20.sna"
    data = read_level(levels, key, {
        key: "78fb4cade58406184f7f0dcc0ca3a705db0c87c65cc7fb0f10afed7d2154f6da"})
    fixed = read_level(levels, "Fix.sna")

    # Hero behavior 39 reads the private pad vector and force, proposes
    # velocity, then samples the camera-relative pad for the next step.
    # Reflex 15 sets the slide factors. These reads cannot establish that
    # a particular peer ever supplied input or reached this behavior.
    require(struct.unpack_from("<I",fixed,0x6b2621+38*12)==(0x228d2b8,) and
            struct.unpack_from("<I",fixed,0x6c1be1+14*12)==(0x229146c,),
            "Unexpected hero slide controller")
    matches(fixed,0x6c2eb5,(4,256),(12,0),(4,254),(12,0),(4,292),
            (13,1059481190),(13,1065353216),(13,1065353216))
    matches(fixed,0x6bf809,(9,11))
    matches(fixed,0x6bf831,(4,189))
    matches(fixed,0x6bf879,(9,14),(13,1017370378),(4,190))
    matches(fixed,0x6c04d9,(2,24),(23,1789516),(4,346),(11,74),(13,1065353216))
    print("Hero behavior 39 reads pad vector and force, reflex 15 configures sliding")

    def word(offset):
        return struct.unpack_from("<I", data, offset)[0]

    def point(offset):
        return tuple(round(x, 2) for x in struct.unpack_from("<fff", data, offset))

    # Actor 28, behavior 2. HitByCollider and GetColliderType == 0.
    require(data[0xab75:].startswith(b"SUN_Grille_Cine_Intro\0") and word(0xab25+8) == 27,
            "Unrecognized entry grille")
    matches(data, 0x99f6f, (0, 0), (1, 0), (1, 66), (1, 4), (3, 205), (12, 0), (0, 8))
    matches(data, 0x9a15f, (4, 69), (28, 126979032))
    print("Grille 28", point(0x691b4), "requires a type-0 collider")

    # The grille actor's origin is above the floor. Use paired floor vertices
    # for steering, not the actor origin or the widest part of the arch.
    for label, left, right in (("entrance",0x260f0,0x260fc),
                               ("inside",0x29aec,0x29af8)):
        a,b=point(left),point(right)
        require(a[0]<b[0] and abs(a[2]-b[2])<.05,"Unexpected pipe floor")
        center=tuple(round((x+y)/2,2) for x,y in zip(a,b))
        print("Pipe",label,"floor center",center,"horizontal width",round(math.dist(a[:2],b[:2]),2))
    print("Entrance arch top",point(0x26108))

    # Markers are initial placements. No collection count is implied.
    markers = [(25, 0x99c5, 0x683f4), (26, 0x9f1d, 0x684b0), (24, 0x9441, 0x68338),
               (27, 0xa475, 0x6856c), (29, 0xb16d, 0x69270), (31, 0xba5d, 0x69498),
               (32, 0xbfb5, 0x69554), (33, 0xc50d, 0x69610)]
    for sequence, (uid, obj, coords) in enumerate(markers, 1):
        standard = obj + 0x158
        name = f"SUN_Lums_Tuyo_{sequence:02}".encode("ascii")
        require(word(standard + 8) == uid-1 and data[standard+80:].startswith(name+b"\0"),
                f"Unexpected pipe marker {uid}")
        print("Pipe marker", uid, point(coords))

    # Actor 18's initial and working DSG buffers have matching waypoint,
    # linked protagonist, radius and World bit number. Its first-run
    # behavior 3 uses If4 / Lesser / Ultra / DistanceToWP on these fields.
    matches(data, 0x8725f, (0, 3), (1, 6), (2, 24), (11, 3), (3, 17), (11, 1), (11, 6), (0, 8))
    require(word(0x4b29+8) == 17 and data[0x4b29+80:].startswith(b"SUN_THX_Tuyo_Fin\0"),
            "Unexpected pipe controller")
    for block in (0x92073, 0x90ed7):
        require(word(block+0x58) == 0x791c67c and word(block+0x60) == 0x21515a0 and
                word(block+0x6c) == 0x40c00000 and word(block+0x950) == 1090,
                "Unexpected pipe trigger fields")
    require(struct.unpack_from("<II", fixed, 0x61d29f) == (2, 0x1a22d0) and
            struct.unpack_from("<I", fixed, 0x190)[0] == 0x1a2428 and
            struct.unpack_from("<II", fixed, 0x2ec) == (0, 0x21515a0),
            "Unexpected hero reference")
    trigger = point(0x9d997)
    require(math.dist(trigger, point(0x63cc8)) > 6, "Actor position no longer distinct from trigger")
    print("Pipe end 18", trigger, "requires hero distance < 6 on an If4 update")

    # Actor 13 is the level controller. These are command values,
    # not player HP or a count of the eight markers.
    for start, command, destination in ((0x8252b, 2, 0x825a7), (0x8256b, 99, 0x825b7)):
        matches(data, start, (1, 4), (11, 0), (12, command), (0, 8), (4, 86),
                (20, 0x7900020 + destination - 0x8133b))
        require(data[destination:].startswith(b"learn_10\0"), "Unexpected next level")
    print("Actor 13 commands 2 and 99 select Learn_10")


def slide_report(frames,movement,release,exit_tick,*,players=4,owners=None):
    """Compare sent controls, host-held masks, native inputs and travel.

    Stop each seat independently at its first approach, before any
    scripted repositioning. Actor 18 watches P1, so a later arrival
    by another seat counts until the first lock (or the historical
    unlocked map boundary). Never concatenate disjoint control windows.
    """
    window=[r for r in frames if r[1]=="jail_20" and release<=r[0]<=exit_tick]
    require(players in (2,3,4) and window and [r[0] for r in window]==list(range(release,exit_tick+1)) and
            all(not r[2] and all(len(group)==players for group in r[3:]) for r in window),
            "Incomplete four-seat slide window")
    result=[]
    for seat in range(1,players+1):
        i=seat-1
        sent=held=applied=moving=0
        last=arrival=None
        floor=window[0][3][i][2]
        nearest=math.inf
        lease=None
        peak=0.
        for t,_,scene,positions,keys,controls in window:
            p=positions[i]
            require(len(p)==3 and all(math.isfinite(x) for x in p),"Missing seat position")
            sent+=bool(controls[i]&15)
            held+=bool(keys[i]&15)
            if seat>1:
                row=movement.get((t,seat))
                require(row is not None,f"Missing P{seat} native input at {t}")
                generation,wanted,mapped,active,xyz=row
                if lease is None:
                    lease=generation
                require(lease and generation==lease and (owners is None or generation==owners[i]) and
                        (wanted&15)==(keys[i]&15) and
                        math.dist(p,xyz)<8,f"P{seat} native sample diverged at {t}")
                applied+=bool(wanted&15 and (wanted&15)==(active&15)==(mapped&wanted&15))
            if last is not None:
                step=math.dist(p,last)
                peak=max(peak,step)
                moving+=bool(keys[i]&15 and .01<step<8)
            nearest=min(nearest,math.dist(p,(393.22,321.30,275.93)))
            floor=min(floor,p[2])
            last=p
            if nearest<6:
                arrival=t
                break
        descent=window[0][3][i][2]-floor
        if not sent:
            status="neutral input, steering untested" if not held else "unexpected host input"
        elif not held or (seat>1 and applied!=held):
            status="input mismatch"
        elif peak>=8:
            status="discontinuous position"
        elif min(sent,moving)<60:
            status="insufficient controlled travel"
        elif nearest<6 and descent>160:
            status="reached pipe end"
        else:
            status="pipe end not reached"
        result.append(dict(seat=seat,sent=sent,held=held,applied=applied if seat>1 else None,
                           moving=moving,drop=round(descent,2),arrival=arrival,
                           closest_before_arrival=round(nearest,2),status=status))
    return result


def audit_slide(path,release,exit_tick,*,players=4,frames=None,visit=None):
    with path.with_suffix(".interaction.log").open() as source:
        ticks={int(r[2]):int(r[1]) for r in map(str.split,source)
               if r[:1]==["LEVEL"] and r[3].lower()=="jail_20"}
    require(release in ticks and ticks[release]<=exit_tick,"Missing release tick")
    if frames is None:
        with (path.parent/"frames.jsonl").open() as source:
            frames=list(map(json.loads,source))
    end=exit_tick-ticks[release]+release
    require(all(ticks.get(t)==ticks[release]+t-release for t in range(release,end+1)),
            "Unmatched native ticks")
    if visit is None:
        from campaign.compile_events import parse_trace
        visit,=parse_trace(path.read_bytes())
    owners=None
    movies=[r for r in visit["rows"] if visit["automatic"].get(r[0],())[:2]==("SCENE",18)]
    if movies:
        (line,local,edge),=movies
        token=visit["automatic"][line][2]
        start=ticks[release]-release+1
        lock=start+local-1
        require(edge[1:]==(18,13,14,0,3,4) and
                visit["boundary"]==dict(tick=exit_tick,event="EXIT",target="learn_10",group=0) and
                ticks[release]<lock<exit_tick,
                "Unpaired Jail departure lock")
        movie=[r for r in frames if lock<=r[0]<=exit_tick]
        require(len(movie)==exit_tick-lock+1 and all(r[:3]==[t,"jail_20",token] and
                not any(r[4]+r[5]) for t,r in enumerate(movie,lock)), "Interrupted Jail departure")
        owners=range(1,players+1)  # Fresh uninterrupted Story sockets, joined in order.
        exit_tick,end=lock-1,local-1
    movement={}
    with path.with_suffix(".movement.log").open() as source:
        for r in map(str.split,source):
            if r[:1]!=["MOVE1"] or r[4].lower()!="jail_20" or not release<=int(r[1])<=end:
                continue
            key=(ticks[int(r[1])],int(r[2]))
            require(key not in movement,"Repeated native movement step")
            movement[key]=(int(r[3]),*map(int,r[5:8]),tuple(map(float,r[11:14])))
    return slide_report(frames,movement,ticks[release],exit_tick,players=players,owners=owners)


def observe(folder, require_exit=False, *, slide=False, require_party=False):
    traces = []
    for path in sorted(folder.glob("*.trace")):
        rows = [line.lower().split() for line in path.read_text().splitlines() if line.strip()]
        visits = [r for r in rows if r[0] == "visit"]
        if any(r[2] == "jail_20" for r in visits):
            require(visits == [["visit", "1", "jail_20"]], "Mixed visits in Jail_20 trace")
            traces.append((path, rows))
    require(len(traces) == 1, "Need one Jail_20 trace")
    path, rows = traces[0]
    release = [int(r[1]) for r in rows if r[0] == "auto" and r[2:4] == ["end_scene", "15"]]
    grille = [int(r[1]) for r in rows if r[:1] == ["edge"] and
              r[2:] == ["jail_20", "28", "17", "21", "0", "2", "3"]]
    pipe = [(int(r[1]), r[7], r[8]) for r in rows if r[0] == "edge" and
            r[2:7] == ["jail_20", "18", "13", "14", "0"]]
    exits = [r for r in rows if r[0] == "boundary"]
    print(path.name, "opening release", release, "grille", grille, "pipe edges", pipe, "boundary", exits)
    if slide or require_party:
        trigger=[t for t,a,b in pipe if a=="3" and b in ("4","5")]
        require(len(release)==len(trigger)==len(exits)==1 and release[0]<trigger[0],
                "Missing slide interval")
        report=audit_slide(path,release[0],int(exits[0][1]))
        for seat in report:
            print(json.dumps(seat))
        if require_party:
            require(all(r["status"]=="reached pipe end" for r in report),
                    "A party transition does not establish four controlled descents")
    if require_exit:
        require(len(release) == len(grille) == len(exits) == 1 and
                exits[0][2:4] == ["exit", "learn_10"] and
                any(release[0] < grille[0] < t <= int(exits[0][1]) and a == "3" and b in ("4", "5")
                    for t, a, b in pipe), "Missing ordered opening, grille, pipe and Learn_10 exit")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--definitions", action="store_true")
    parser.add_argument("--require-exit", action="store_true")
    parser.add_argument("--slide", action="store_true",help="Report each seat before the waypoint event")
    parser.add_argument("--require-party", action="store_true",help="Require four controlled descents and exit")
    args = parser.parse_args()
    if args.definitions:
        config = json.loads((ROOT/"patched/local.json").read_text(encoding="utf-8-sig"))
        definitions(Path(config["gog"]).parent/"Data/World/Levels")
    observe(args.folder, args.require_exit or args.require_party,slide=args.slide,require_party=args.require_party)
