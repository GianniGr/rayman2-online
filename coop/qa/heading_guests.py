"""Two real WGL clients drive in turn across a guide handoff on an earned entry."""
import argparse
import asyncio
import json
import math
from pathlib import Path
import tempfile
from unittest.mock import patch

from qa import guide_guests as live
from qa.checkpoint_live import require


def read_axes(lines):
    axes = {1:{}, 2:{}}
    for line in lines:
        row = line.split()
        require(len(row)==11 and row[0]=="HEADING1" and row[4]=="Learn_10", "Bad native heading")
        step,seat,generation = map(int,row[1:4])
        mask,lease,seq,heading = map(int,row[5:9])
        x,y = map(float,row[9:])
        if not (mask & 15):
            continue
        require(step>0 and seat in axes and lease>0 and seq>0 and 1<=heading<=65536,
                "No negotiated camera direction on a moving seat")
        angle = (heading-1)*math.tau/65536
        require(math.dist((x,y),(math.cos(angle),math.sin(angle)))<.0005,
                "Native movement matrix ignored the camera direction")
        value = (mask,lease,seq,heading,generation)
        require(axes[seat].setdefault(step,value)==value, "Contradictory inputs in one step")
    return axes


def check_course(states, samples):
    """Compare actual P2 travel to its own viewport during two held key runs."""
    result = {}
    for key, name, offset in ((1,"forward",math.pi),(8,"right",math.pi/2)):
        # Use the longest contiguous run. Exclude acceleration and braking.
        spans = []
        for t in sorted(samples):
            if samples[t][0] & 15 != key:
                continue
            if not spans or spans[-1][-1]+1 != t:
                spans.append([])
            spans[-1].append(t)
        held = max(spans, key=len, default=[])
        require(len(held)>=50,"No sustained " + name + " control")
        aligned = 0
        travel = 0
        for t in held[20:]:
            angle = (samples[t][3]-1)*math.tau/65536 + offset
            dx,dy = (states[t][i]-states[t-1][i] for i in (3,4))
            advance = dx*math.cos(angle)+dy*math.sin(angle)
            travel += advance
            if advance>.02 and advance>.7*math.hypot(dx,dy):
                aligned += 1
        count = len(held)-20
        require(aligned>=.8*count and travel>2, "P2 reversed or stalled moving " + name)
        result[name] = dict(steps=count,aligned=aligned,travel=round(travel,3),start=held[0])
    require(result["forward"]["start"]<result["right"]["start"],"Wrong turn order")
    return result


async def record(folder,source,start,*,held=False):
    ordinary = live.keyboard
    def drive(port,driver,first):
        keys = ordinary(port,driver,first)
        if driver:
            # Release before the guide takes control, stay still afterwards.
            return keys.replace(f"{first} {first+1220} UP",f"{first} {first+330} UP")
        # A held input crosses the end of the dialogue. It must remain
        # silent throughout voting and then use the restored local view.
        down = first + (840 if held else 1110)
        return keys+f"{down} {first+1360} UP\n{first+1410} {first+1510} RIGHT\n"
    with patch.object(live,"keyboard",drive), patch.object(live,"HOST_FRAMES",3800), \
            patch.object(live,"CLIENT_FRAMES",5100):
        await live.record(folder,source,start)


def verify(folder,*,held=False):
    trace, = (folder/"logs").glob("*.trace")
    world, = (folder/"logs").glob("*.world.log")
    visit, = live.parse_trace(trace.read_bytes())
    scenes,keys,owners = live.timeline(world)
    intervals = live.pages(visit,scenes)
    votes = live.voters(folder,intervals,owners)
    begin,end = next(iter(intervals.values()))[0],max(e for _,e in intervals.values())
    states = live.positions(world,0)
    shared = live.guest_hp(folder,1)
    axes = read_axes(trace.with_suffix(".heading.log").read_text().splitlines())
    result = dict(recording=folder.name,accepted=votes,release=end,seats={})
    if held:
        require(all(not any(keys[t]) for t in range(begin,end) if scenes[t] in intervals),
                "Held direction leaked into the conversation")
        resume = next((t for t in keys if t>=end and keys[t][1]&15),None)
        require(resume and resume-end<=12, "P2 missed the immediate release window")
        first = next((t for t in sorted(axes[2]) if t>=end),None)
        require(first and abs(first-resume)<=4, "Missing first joystick after release")
        result["release_to_input"] = resume-end
        result["first_axis_tick"] = first
    cameras = shared.copy()
    for seat in (1,2):
        guest = folder/str(seat)
        local = live.cameras(guest,seat,scenes,intervals,shared)
        if seat==2:
            cameras.intersection_update(local)
        moving = {t for t,k in keys.items() if not scenes[t] and k[seat-1]&15 and
                  not k[2-seat]&15 and (t<begin if seat==1 else t>end)}
        require(len(moving)>=35,f"Missing P{seat} independent movement window")
        native = moving & axes[seat].keys()
        require(len(native)>=30 and len({axes[seat][t][2] for t in native})>=5,
                f"Missing distinct P{seat} native joystick samples")
        require(len({axes[seat][t][1] for t in native})==1 and
                all(axes[seat][t][0]&15==keys[t][seat-1]&15 for t in native),
                "Heading does not match applied controls")
        sampled = live.corrections(guest,seat,states,keys,moving & shared)
        if seat==2:
            sampled.intersection_update(cameras)
        require(len(sampled)>=10,f"Missing P{seat} local motion readbacks")
        xyz = slice(3*(seat-1),3*seat)
        distance = max(math.dist(states[min(moving)][xyz], states[t][xyz]) for t in sampled)
        require(distance>3,f"P{seat} stayed in place")
        result["seats"][seat] = dict(ticks=len(moving),native=len(native),
                readbacks=len(sampled),distance=round(distance,3))
        if seat==2:
            result["course"] = check_course(states,{t:axes[seat][t] for t in native})
    return result


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    mode=cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--entry-from",type=Path)
    mode.add_argument("--verify",type=Path)
    cli.add_argument("--held",action="store_true")
    args=cli.parse_args()
    folder=args.verify
    if args.entry_from:
        folder=Path(tempfile.mkdtemp(prefix="heading-",dir=live.ROOT/"buildlogs/evidence"))
        print(folder,flush=True)
        asyncio.run(asyncio.wait_for(record(folder,args.entry_from,2720,held=args.held),200))
    print(json.dumps(verify(folder,held=args.held),indent=2))
