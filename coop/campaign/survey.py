"""Batch independent map-entry probes and pair their host snapshots."""
from net.protocol import frame_key
from itertools import groupby


def portal_exit(folder):
    """Audit the two-peer GLob_30 diagnostic, independent of combat damage."""
    from .compile_events import parse_trace
    traces=sorted(folder.glob("*.trace"))
    worlds=list(folder.glob("*.world.log"))
    if len(traces)!=2 or len(worlds)!=1:
        return None
    source,dest=(parse_trace(p.read_bytes()) for p in traces)
    if len(source)!=1 or len(dest)!=1 or source[0]["level"]!="GLob_30" or dest[0]["level"]!="Mapmonde":
        return None
    boundary=source[0]["boundary"] or {}
    if boundary.get("event")!="EXIT" or boundary["target"].lower()!="mapmonde":
        return None
    end=boundary["tick"]
    edges=[(t,key[-2:]) for _,t,key in source[0]["rows"] if key[1:5]==(42,15,23,0)]
    if [pair for _,pair in edges[-2:]]!=[(2,3),(3,6)]:
        return None
    start,finish=edges[-2][0],edges[-1][0]
    if not start<finish<end:
        return None
    ai=traces[0].with_suffix(".trace.ai")
    if not ai.exists():
        return None
    calls=[r.split() for r in ai.read_text().splitlines() if r.startswith("GLob_30 ")]
    contact=[r[4:] for r in calls if r[1:3]==[str(start),"42"]]
    seats=[int(c[1]) for c in contact if c[0]=="PORTAL_CENTER_SEAT"]
    if seats not in ([1],[2]):
        return None
    seat=seats[0]
    i=contact.index(["PORTAL_CENTER_SEAT",str(seat)])
    if (i<1 or contact[i-1]!=["eFunc_DistanceToPersoCenter","-1"] or
        contact[i+1:i+3]!=[["eCond_Lesser","1"],["eCond_Et","1"]] or
        not any(r[1:3]==[str(end),"42"] and r[4:]==["eProc_ChangeMap","-1"] for r in calls)):
        return None
    with worlds[0].open() as stream:
        frames={(int(t),key):body for key,t,*body in map(str.split,stream)
                if int(t) in (start,end,end+1)}
    for t in (start,end,end+1):
        if (frames.get((t,"OWNERS"))!=["1","2","0","0"] or
            frames.get((t,"STATE"),[])[3:4]!=["1"] or (t,"WORLD") not in frames):
            return None
    world=frames[start,"WORLD"]
    life=frames.get((start,"LIFE"))
    if (not life or len(world)<5 or world[3]!="0" or
        int(world[seat-1])<=0 or int(life[0]) & (1<<(seat-1)) or
        not any(v.startswith("42,pastille,YAM_PastilleVer,") for v in world[4:])):
        return None
    return dict(seat=seat,contact=start,animation=finish,exit=end,destination=dest[0]["level"])


def entry_batches(levels):
    """Keep consecutive entries together to exercise in-process teardown."""
    for offset in range(0,len(levels),23):
        yield levels[offset:offset+23]


def snapshots(lines, names):
    """Yield only complete WORLD records. A second player needs a matching STATE."""
    current = pending = None
    for line in lines:
        key = frame_key(line)
        if key is None:
            continue
        kind, tick = key
        if tick in names:
            current = names[tick]
        if kind == b"STATE":
            pending = tick if line.split()[5] == b"1" else None
        elif kind == b"WORLD":
            yield current, tick, pending == tick, line.split()
            pending = None


def verify_scene_batch(visits, names, lines):
    """Compare every native visit in order, even during a multi-map sweep."""
    current = None

    def tagged():
        nonlocal current
        for line in lines:
            key = frame_key(line)
            if not key:
                continue
            if key[1] in names:
                current = key[1]
            if current is not None and names[current].lower()!="menu":
                yield current,line

    checked=[]
    for first, group in groupby(tagged(),lambda pair:pair[0]):
        index=len(checked)
        if index>=len(visits) or visits[index]["level"].lower()!=names[first].lower():
            raise ValueError("unexpected scene visit")
        sample=verify_scene_stream(visits[index],first,(line for _,line in group))
        checked.append(dict(level=names[first],first=first,**sample))
    if len(checked)!=len(visits):
        raise ValueError("missing scene visit")
    return checked


def verify_scene_stream(visit, first, lines):
    """Cross-check a single-map diagnostic's dispatches against published tokens.

    The unpaced map probe has no reconnects, pauses or input. Map-relative
    simulation frame one corresponds to the first world tick in maps.txt.
    """
    changes = {}
    opened = 0
    until_exit = False
    automatic = visit.get("automatic",{})
    native_movie = False
    for line, frame, _ in visit["rows"]:
        tag = visit["applied"].get(line) or automatic.get(line)
        if not tag or tag[0] not in ("SCENE","SCENE_TO_EXIT","END_SCENE","NEXT_PAGE"):
            continue
        token = tag[2]
        if tag[0] == "NEXT_PAGE":
            if not native_movie or not opened or token == opened or line not in automatic:
                raise ValueError("unpaired guide page")
            opened = token
        elif tag[0] != "END_SCENE":
            if opened:
                raise ValueError("overlapping scene dispatches")
            opened = token
            native_movie = line in automatic
            until_exit = tag[0] == "SCENE_TO_EXIT"
        else:
            if opened != token or until_exit or native_movie != (line in automatic):
                raise ValueError("scene closed with a different token")
            opened = 0
        changes[first+frame-1] = opened
    boundary=(visit["boundary"] or {}).get("event")
    # A bounded capture can end in native playback without proving a handoff.
    if opened and not native_movie and boundary != "WIPE" and not (until_exit and boundary=="EXIT"):
        raise ValueError("scene still open")
    current = samples = active = 0
    pending = paired = None
    for line in lines:
        key = frame_key(line)
        if not key or key[1]<first:
            continue
        kind, tick = key
        if kind == b"SCENE":
            if pending is not None:
                raise ValueError("duplicate or unconsumed scene token")
            pending = tick,int(line.split()[2])
        elif kind == b"STATE":
            paired = tick if line.split()[5]==b"1" else None
        elif kind == b"WORLD":
            current = changes.pop(tick,current)
            if tick != first+samples or paired != tick or pending != (tick,current):
                raise ValueError("scene snapshot mismatch at tick %d" % tick)
            active += int(bool(current))
            samples += 1
            pending = paired = None
    if changes or pending or not samples:
        raise ValueError("scene evidence incomplete")
    result = dict(paired=samples,cinematic=active)
    if automatic:
        result.update(native_edges=len(automatic),native_open=bool(opened and native_movie))
    return result
