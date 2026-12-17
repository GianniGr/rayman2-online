"""Read-only audit of a native GenCheckpoint overlap recording.

Use python -B -m qa.marker_receipt DIRECTORY [--restore] [--rearmed].
Preserve the host checkpoint pair, checkpoint.log, world.txt and life.log.
--restore also requires wipe.txt and the subsequent 300 ticks. --rearmed
requires the new MARKER_SAVE receipt after a successful earlier restore.
Historical proximity alone never identifies the triggering player.
"""
import argparse
import json
import math
from pathlib import Path

from net.checkpoints import registered_world, validate
from net.protocol import frame_key
from qa.checkpoint_live import require, lines


def frames(path, first, last):
    rows = {}
    with path.open("rb") as stream:
        for line in stream:
            if not line.startswith((b"WORLD ",b"STATE ",b"LIFE ",b"EXTRA ",b"ACTIVE ",b"OWNERS ")):
                continue
            fields = line.split()
            tick = int(fields[1])
            if not first <= tick <= last:
                continue
            frame = rows.setdefault(tick,{})
            require(frame_key(line) and fields[0] not in frame, "Broken or duplicate host frame")
            frame[fields[0]] = fields[2:]
    return rows


def party(frame):
    require(all(k in frame for k in (b"STATE", b"WORLD", b"LIFE")), "Missing host channels")
    state, world = frame[b"STATE"], frame[b"WORLD"]
    extra = frame.get(b"EXTRA", [b"0"])
    mask = (1 | int(state[3])<<1 | int(extra[0]))
    if b"ACTIVE" in frame:
        mask = int(frame[b"ACTIVE"][0])
    if b"OWNERS" in frame:
        owners = list(map(int,frame[b"OWNERS"]))
        seats = sum(1<<i for i,v in enumerate(owners) if v)
        require(seats == mask and len(set(owners)-{0}) == sum(bool(v) for v in owners),
                "Missing or duplicate active owner")
    require(mask and mask&12==int(extra[0]) and not int(frame[b"LIFE"][0]), "Invalid or dead party")
    players = {}
    for i,offset in enumerate((0,4,1,6)):
        if mask & (1<<i):
            xyz = state if i<2 else extra
            require(int(world[i] if i<2 else extra[offset+3])>0, "Invalid player health")
            players[i+1] = tuple(map(float,xyz[offset:offset+3]))
    return mask, players


def traversed(frames_by_tick,tick,seat,prior,resumed):
    """Match the logged support within the same contiguous owner history."""
    latest = frames_by_tick[tick]
    owners = latest.get(b"OWNERS")
    current = party(latest)[1][seat]
    if not resumed and math.dist(prior,current)<.01:
        return True
    if not 1-.0001<=math.dist(prior[:2],current[:2])<=2.0001 or abs(prior[2]-current[2])>.151:
        return False
    for t in range(tick-1,max(0,tick-90),-1):
        frame = frames_by_tick.get(t)
        if not frame or b"LIFE" not in frame or int(frame[b"LIFE"][0]):
            return False
        if owners and (b"OWNERS" not in frame or frame[b"OWNERS"][seat-1]!=owners[seat-1]):
            return False
        pos = party(frame)[1].get(seat)
        if pos is None or math.dist(pos,current)>1.0001:
            return False
        if tick-t>=3 and math.dist(pos,prior)<.01:
            return True
        current = pos
    return False


def verify(folder, *, restore=False, rearmed=False, generation=None):
    # A later automatic rescue can move the marker generation to the backup.
    if generation is None:
        row = (folder/"checkpoint.txt").read_bytes()
        state = (folder/"checkpoint-state.bin").read_bytes()
    else:
        row, state = generation
    _,level,key,*coordinates = row.decode("ascii").split()
    tick = int(key)
    require(validate(row,state,level,tick), "Mismatched position and checkpoint state")
    coords = tuple(map(float,coordinates))
    saved = [coords[i:i+3] for i in range(0,len(coords),3)]
    events = lines(folder/"checkpoint.log")
    capture = f"CAPTURE {row.decode().strip()} OVERLAP"
    require(events.count(capture)==1, "Missing exact proximity capture")
    world = folder/"world.txt"
    if not world.exists():
        captures=list(folder.glob("session-*.world.log"))
        require(len(captures)==1,"Expected a single recorded host visit")
        world=captures[0]
    boundary = int((folder/"wipe.txt").read_text()) if restore else tick
    frames_by_tick = frames(world,max(1,tick-89),boundary+(300 if restore else 0))
    require(tick in frames_by_tick,"No marker frame")
    frame = frames_by_tick[tick]
    mask, players = party(frame)
    require((4 if mask&12 else 2)==len(saved),"Wrong checkpoint format for active seats")
    markers = {}
    for item in frame[b"WORLD"][4:]:
        data = item.split(b",")
        if data[1:3]==[b"GenCheckpoint",b"CHR_CheckP"]:
            markers[int(data[0])] = tuple(map(float,data[6:9]))
    candidates = [(uid,seat) for uid,point in markers.items() for seat,pos in players.items()
                  if math.dist(pos,saved[seat-1])<.01 and math.dist(pos,point)<=1.501]
    require(candidates,"No living player at an observed checkpoint marker")
    receipts = [line.split() for p in (folder/"life.log",*folder.glob("*.life.log"))
                if p.is_file() for line in lines(p)
                if line.startswith(f"MARKER_SAVE {level} {tick} ")]
    result = dict(level=level,checkpoint=tick,mask=mask,proximity=candidates,
                  registered_world=registered_world(state),trigger=None)
    if receipts:
        require(len(receipts)==1 and len(receipts[0])==13, "Ambiguous marker receipt")
        data = receipts[0]
        uid,seat,active,resumed = map(int,data[3:7])
        anchor,prior = tuple(map(float,data[7:10])),tuple(map(float,data[10:]))
        require((uid,seat) in candidates and mask==active and resumed in (0,1)
                and all(math.isclose(a,b,abs_tol=.00001,rel_tol=.0000051)
                        for a,b in zip(anchor,markers[uid]))
                and math.dist(anchor,players[seat])<=1.50001, "Unrelated marker identity or owner")
        require(traversed(frames_by_tick,tick,seat,prior,resumed),
                "No traversed support sample")
        if resumed:
            earlier = [r.split() for r in events[:events.index(capture)] if r.startswith("RESTORE ")]
            require(earlier and earlier[-1][2]==level and math.dist(anchor,prior)>1.5,
                    "No verified approach after restore")
            old = tuple(map(float,earlier[-1][4:-1]))
            require(len(old) in (6,12) and all(math.dist(anchor,old[i:i+3])>3.5
                    for i in range(0,len(old),3)), "Recaptured previous marker area")
        result["trigger"] = dict(actor=uid,seat=seat,after_restore=bool(resumed))
    if rearmed:
        require(result["trigger"] and result["trigger"]["after_restore"],"Missing rearmed marker proof")
    if restore:
        event = f"RESTORE {row.decode().strip()} WIPE"
        require(events.count(event)==1 and events.index(event)>events.index(capture)
                and tick<boundary and boundary in frames_by_tick
                and int(frames_by_tick[boundary][b"LIFE"][0])&mask==mask, "Missing party wipe or restore")
        for t in range(boundary+1,boundary+301):
            require(t in frames_by_tick and party(frames_by_tick[t])[0]==mask,"Party continuity failed")
        first = party(frames_by_tick[boundary+1])[1]
        error = max(math.dist(point,saved[seat-1]) for seat,point in first.items())
        require(error<.01,"Restored positions differ from saved party")
        result.update(first=boundary+1,max_error=error,alive_ticks=300)
    return result


if __name__=="__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("folder",type=Path)
    cli.add_argument("--restore",action="store_true")
    cli.add_argument("--rearmed",action="store_true")
    print(json.dumps(verify(**vars(cli.parse_args()))))
