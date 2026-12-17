"""Two hidden WGL guests on an earned Learn_10 visit.

python -B -m qa.guide_guests --record --entry-from PATH_TO_OPENING_TRAVERSAL
python -B -m qa.guide_guests --verify PATH_TO_GUIDE_GUESTS

The menu, movement and votes use the native clients' scripted keyboards. No
host movement, forced checkpoint, level override or synthetic network peer.
Earlier builds prove the numbered vote prompt only. Current builds also
check each local caption draw without recording its text. Keep the capture private.
"""
import argparse
import asyncio
from contextlib import redirect_stdout
import hashlib
import json
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from unittest.mock import patch

from abilities.early_route import copy_entry
from campaign.compile_events import GUIDES, parse_trace
from net import host, server
from net.progress import Progress, valid_entry
from net.protocol import frame_key
from qa.checkpoint_live import require
from qa.peer_check import CODE, fingerprint
from qa.playtest_report import _host, _records
from qa.private_live import check_join, join_keys
from qa.story_receipt import guest_hp
from qa.wgl_checkpoint import ROOT, positions

CAPTIONS = {tag:first for tag,first,_ in GUIDES.values()}
HOST_FRAMES = 3250
CLIENT_FRAMES = 4600


def keyboard(port, driver, start):
    keys = join_keys(port)
    # Allow for menu, map load and native landing. Steer northwest along
    # the measured opening approach, then resume forward after the vote.
    if driver:
        keys += f"{start} {start+1220} UP\n{start+28} {start+215} LEFT\n"
    # Separate edges and stagger the guests so partial votes remain visible.
    for t in range(start+210+(0 if driver else 36), CLIENT_FRAMES-120, 80):
        keys += f"{t} {t+4} ENTER\n"
    return keys


def launch(folder, port, env, driver, start):
    folder.mkdir()
    (folder/"keys").write_text(keyboard(port, driver, start))
    cfg = dict(env, R2_REGRESS_ADVSET="1", OSO_DEMO_WINDOW="1", OSO_PACE="1",
               OSO_PROFILE=str(folder/"profile"), OSO_INPUT_SAMPLES="1",
               OSO_CAPTURE_AT=",".join(str(start+t) for t in (280,550,850,1130)),
               OSO_FRAME_BMP=str(folder/"shot"), OSO_MENU_TRACE=str(folder/"menu"))
    for name in ("GL", "VIEW", "CORRECTION", "APPLY", "COMMIT", "CAMERA", "HUD", "VOTE", "CAPTION", "SAMPLE"):
        cfg[f"OSO_{name}_LOG"] = str(folder/(name.lower()+".log"))
    return subprocess.Popen([sys.executable, "-B", "runtime.py", "client",
        "client/build/Release/Rayman2.exe", str(folder/"frames"), "--gl3",
        "--level", "-", "--input", str(folder/"keys"), "--frames", str(CLIENT_FRAMES),
        "--timeout", "155", "--present", "1", "--ini", "LanguageChosen=0"],
        cwd=ROOT, env=cfg, creationflags=subprocess.CREATE_NO_WINDOW)


def observe_votes(log):
    """Record only a new accepted vote. The original relay makes every decision."""
    original = server.SceneVotes.vote

    def observe(ballot, peer, tick, token):
        voter = (peer.slot, peer.lease.generation)
        already = voter in ballot.votes
        result = original(ballot, peer, tick, token)
        if not already and voter in ballot.votes:
            print("ACCEPT", ballot.last, tick, token, *voter,
                  peer.seats.identities[peer.slot-1], file=log, flush=True)
        return result

    return patch.object(server.SceneVotes, "vote", observe)


async def record(folder, source, start):
    save = folder/"campaign.json"
    copy_entry(source, save)
    build = fingerprint("host")
    require(build == fingerprint("guest"), "Mismatched installed guest and host")
    entry = Progress.for_campaign(save, 3).entry
    labels = ROOT/"client/Rayman2.exe/src/oso_labels.h"
    manifest = dict(build=build, start=start, captions=b"OSO_CAPTION_LOG" in labels.read_bytes(),
                    digest=hashlib.sha256(save.read_bytes()+entry.read_bytes()).hexdigest())
    (folder/"run.json").write_text(json.dumps(manifest))
    args = host.parse_args(["--story", "--campaign", str(save), "--players", "2",
                            "--capacity", "2", "--persistent", "--port", "0",
                            "--trace-dir", str(folder/"logs"), "--record-world",
                            "--frames", str(HOST_FRAMES)])
    args.bind = "127.0.0.1"
    clean = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    closed = asyncio.Event()
    jobs = []
    with patch.dict(os.environ, clean, clear=True), (folder/"host.txt").open("x") as log, \
            redirect_stdout(log), (folder/"accepted.log").open("x") as votes, observe_votes(votes):
        task = asyncio.create_task(host.session(folder, args, closed))
        try:
            while not args.port:
                if task.done():
                    await task
                    raise RuntimeError("Host stopped before listening")
                await asyncio.sleep(.05)
            jobs.append(launch(folder/"1", args.port, clean, True, start))
            await asyncio.sleep(.8)
            jobs.append(launch(folder/"2", args.port, clean, False, start))
            while not task.done():
                require(all(j.poll() in (None, 0) for j in jobs), "WGL guest failed")
                await asyncio.sleep(.1)
            await task
            while any(j.poll() is None for j in jobs):
                await asyncio.sleep(.1)
            require(all(j.returncode == 0 for j in jobs), "Unclean guest exit")
            for idx in ("1", "2"):
                check_join((folder/idx/"menu").read_text(), args.port)
        finally:
            closed.set()
            if not task.done():
                task.cancel()
            await asyncio.gather(task, return_exceptions=True)
            for job in jobs:
                if job.poll() is None:
                    await host.stop_engine(job, folder/"stop")


def tagged(token):
    return token & 0xe0000000 in CAPTIONS


def pages(visit, scenes):
    events = visit["dialogue"]
    require(visit["level"].lower()=="learn_10" and not visit["boundary"] and
            events and events[0]["actor"]==54, "Expected the Learn_10 first guide")
    intervals = {}
    while events:
        actor=events[0]["actor"]
        require(actor in GUIDES,"Unexpected speaker")
        tag,_,count=GUIDES[actor]
        group,events=events[:count+1],events[count+1:]
        require([e["event"] for e in group]==["BEGIN"]+["NEXT"]*(count-1)+["END"] and
                all(e["actor"]==actor for e in group) and group[-1]["token"]==group[-2]["token"],
                f"Incomplete guide {actor}")
        for n,(page,after) in enumerate(zip(group,group[1:]),1):
            first,stop,token=page["frame"],after["frame"],page["token"]
            require(token not in intervals and token & 0xff000000 == tag | n<<24 and
                    token & 0xffffff and first<stop and all(scenes.get(t)==token for t in range(first,stop)),
                    f"Wrong or discontinuous page {n}")
            intervals[token]=(first,stop)
        require(scenes.get(group[0]["frame"]-1)==scenes.get(group[-1]["frame"])==0,
                "Guide did not release its scene cleanly")
    require(all(token in intervals and intervals[token][0]<=tick<intervals[token][1]
                for tick,token in scenes.items() if tagged(token)), "Guide scene outside dialogue")
    return intervals


def voters(folder, intervals, owners):
    accepted, leases = {}, {}
    for _, (last, tick, token, seat, lease, owner) in _records(folder/"accepted.log", b"ACCEPT", 6):
        if not tagged(token):
            continue
        require(token in intervals and seat in (1,2), "Unknown guide voter or token")
        first, stop = intervals[token]
        require(first <= tick <= last < stop and owner == owners[tick][seat-1] and owner and
                lease and leases.setdefault(seat, lease)==lease and (token,seat) not in accepted,
                "Stale, duplicate or reassigned vote")
        accepted[token,seat] = last
    applied = {}
    for line in (folder/"skip-applied.txt").read_text().splitlines():
        tick, token, level, mask = line.split()
        tick, token = int(tick), int(token)
        if not tagged(token):
            continue
        require(token in intervals and token not in applied and level.lower()=="learn_10" and
                mask=="3" and all(0 < accepted.get((token,s),0) <= tick for s in (1,2)) and
                tick < intervals[token][1], "Missing unanimous, current native approval")
        applied[token] = tick
    require(list(applied)==list(intervals), "Not every page received its own native approval")
    return len(accepted)


def timeline(world):
    tables = {b"SCENE":{}, b"KEYS":{}, b"OWNERS":{}}
    with world.open("rb") as stream:
        for line in stream:
            if not line.startswith((b"SCENE ",b"KEYS ",b"OWNERS ")):
                continue
            key = frame_key(line)
            require(key, "Malformed guide host frame")
            kind, tick = key
            table = tables[kind]
            require(tick == len(table)+1, "Discontinuous host frames")
            values = tuple(map(int,line.split()[2:]))
            table[tick] = values[0] if kind==b"SCENE" else values[:4]
    require(tables[b"SCENE"].keys()==tables[b"KEYS"].keys()==tables[b"OWNERS"].keys(),
            "Missing authoritative frames")
    return tables[b"SCENE"], tables[b"KEYS"], tables[b"OWNERS"]


def hud(guest, seat, intervals):
    displayed = {}
    tokens = list(intervals)
    previous = 0
    for line in (guest/"hud.log").read_text().splitlines():
        row = line.split()
        if row[:1]!=["HUD"] or row[9:10]!=["PAGE"]:
            continue
        page, count = int(row[10]), int(row[-3])
        action = " ".join(row[11:-3])
        require(int(row[1])>previous and row[2]=="0" and min(map(int,row[7:9]))>0 and
                row[-2:]==["OF","2"] and ((action=="ENTER TO VOTE" and count in (0,1))
                or (action=="VOTED" and count in (1,2))), "Invalid guest vote HUD")
        previous = int(row[1])
        if not displayed or page!=(tokens[len(displayed)-1]>>24 & 31):
            require(len(displayed)<len(tokens) and page==(tokens[len(displayed)]>>24 & 31),
                    "Stale or skipped HUD page")
            displayed[tokens[len(displayed)]]=[]
        rows=displayed[tokens[len(displayed)-1]]
        require(not rows or (rows[-1][1]<=count and
                (rows[-1][0]!="VOTED" or action=="VOTED")), "Reversed vote HUD")
        rows.append((action,count))
    require(len(displayed)==len(intervals) and
            all(rows[0][0]=="ENTER TO VOTE" and rows[-1]==("VOTED",2)
                for rows in displayed.values()), "Missing rendered guide pages or confirmation")
    # Earlier clients only log the rendered text. Newer clients also bind
    # each rendered line to a scene token and a guest snapshot tick.
    if (guest/"vote.log").exists():
        prompts = []
        previous = 0
        for _,(tick, local, token, members, yes, page) in _records(guest/"vote.log", b"PROMPT", 6):
            if not page and not tagged(token):
                continue
            require(token in intervals and page==(token>>24 & 31) and local==seat and
                    members==3 and 0<=yes<=3 and previous<=tick and
                    intervals[token][0]<=tick<intervals[token][1], "Stale guest prompt")
            previous = tick
            prompts.append((token,"VOTED" if yes & (1<<(seat-1)) else "ENTER TO VOTE",
                            bin(yes).count("1")))
        require(prompts==[(n,*row) for n,rows in displayed.items() for row in rows],
                "HUD does not match guest scene or vote state")
    return dict(pages=len(displayed), tick_bound=(guest/"vote.log").exists(),
                voted_pages=sum(any(action=="VOTED" for action,_ in rows)
                                for rows in displayed.values()))


def captions(guest, seat, intervals, applied):
    observed, languages = set(), set()
    previous = 0
    for _,(t,local,token,language,handle,drawn) in _records(guest/"caption.log",b"CAPTION",6):
        require(token in intervals and seat==local and 0<=language<5 and
                previous<=t and intervals[token][0]<=t<intervals[token][1] and
                tagged(token) and handle==CAPTIONS[token & 0xe0000000]-1+(token>>24 & 31),
                "Stale or mismatched local caption")
        require(drawn==1, "Local caption missing or undrawn")
        previous = t
        languages.add(language)
        if t in applied:
            observed.add(token)
    require(observed==intervals.keys() and len(languages)==1,
            "Missing local caption page or inconsistent language")
    return dict(caption_pages=len(observed),language=languages.pop())


def cameras(guest, seat, scenes, intervals, applied):
    observed, returned = set(), set()
    epoch = None
    for _,(visit,t,local,mask,dead,placed,mode,target) in _records(guest/"camera.log",b"CAMERA",8):
        if t not in applied or not t:
            continue
        token = scenes[t]
        if token in intervals:
            require(local==seat and mask==3 and not dead and mode==3 and target==0 and
                    epoch in (None,visit), f"Wrong page camera on seat {seat}")
            observed.add(token)
            epoch = visit
        if (epoch==visit and local==seat and mask==3 and not dead and mode==1 and
                target==seat and placed & (1<<(seat-1)) and not token):
            returned.add(t)
    require(observed==intervals.keys(), f"Missing page camera on seat {seat}")
    releases=[end for _,end in intervals.values() if not scenes.get(end)]
    require(releases and all(any(end<=t<next_begin for t in returned)
            for end,next_begin in zip(releases,[start for token,(start,_) in intervals.items()
            if (token>>24 & 31)==1][1:]+[max(scenes)+1])),
            f"Missing local camera recovery on seat {seat}")
    return returned


def corrections(guest, seat, states, keys, moved):
    """Local readbacks distinguish a restored actor from an idle HUD."""
    offset = 3*(seat-1)
    matched = set()
    for line in (guest/"correction.log").read_text().splitlines():
        row = line.split()
        require(len(row)==20 and row[0]=="CORRECTION" and int(row[4])==seat,
                "Unexpected correction identity")
        t = int(row[2])
        if t not in moved:
            continue
        authoritative = states[t][offset:offset+3]
        require(math.dist(tuple(map(float,row[14:17])),authoritative)<.01 and
                int(row[6])==keys[t][seat-1], "Stale correction or controls")
        if math.dist(tuple(map(float,row[17:20])),authoritative)<.01:
            matched.add(t)
    return matched


def verify(folder):
    run = json.loads((folder/"run.json").read_text())
    save = folder/"campaign.json"
    meta = json.loads(save.read_text())
    entry = Progress.for_campaign(save, 3).entry.read_bytes()
    require(CODE.fullmatch(run["build"]) and valid_entry(entry, "Learn_10") and
            run["digest"]==hashlib.sha256(save.read_bytes()+entry).hexdigest() and
            (meta["revision"],meta["previous"],meta["level"])==(3,"Jail_20","Learn_10") and
            "CAMPAIGN 3 Learn_10 1" in (folder/"host.txt").read_text().splitlines(),
            "Missing earned Learn_10 entry")
    trace, = (folder/"logs").glob("*.trace")
    world, = (folder/"logs").glob("*.world.log")
    visit, = parse_trace(trace.read_bytes())
    scenes, keys, owners = timeline(world)
    intervals = pages(visit, scenes)
    accepted = voters(folder, intervals, owners)
    first, end = visit["dialogue"][0]["frame"], visit["dialogue"][-1]["frame"]
    states, hp = positions(world, 0), _host(world)
    require(states.keys()==hp.keys()==scenes.keys(), "Host timeline disagreement")
    edges = [(t, key[1:]) for _,t,key in visit["rows"]]
    for event in visit["dialogue"]:
        actor,t=event["actor"],event["frame"]
        if event["event"]=="END":
            require((t,(actor,23,32,1,3,1)) in edges, "Missing guide exit")
        elif event["event"]=="BEGIN":
            require(any(k<t and key==(actor,23,32,0,2,3) for k,key in edges), "Missing guide approach")
    require(any(t<first and keys[t][0]&1 and not scenes[t] for t in keys)
            and all(not keys[t][1] for t in keys)
            and all(not any(keys[t]) for t in range(first,end) if scenes[t] in intervals),
            "Expected one moving hero with no controls leaking through the guide")
    resumed = next((t for t,k in edges if t>end and k==(1,0,0,0,2,37)),None)
    require(resumed, "Missing native movement after guide")
    shared = guest_hp(folder,1)
    moved = {t for t in shared if t>=resumed and keys[t][0]&1 and not keys[t][1] and
             not scenes[t] and math.dist(states[t][:3], states[end][:3])>1}
    require(len(moved)>=10, "Missing player-driven displacement after release")
    guests = {}
    common = set(moved)
    for seat in (1,2):
        guest = folder/str(seat)
        require(any("mode=9 lvl=Learn_10 " in line for line in (guest/"frames").read_text().splitlines())
                and any(len(set(p.read_bytes()[54::97]))>=16 for p in guest.glob("shot-*.bmp")),
                "Missing WGL gameplay")
        applied = set()
        for _,row in _records(guest/"apply.log",b"APPLY",9):
            t,local,a,b = row[:4]
            require(t in hp and local==seat and [a,b]==[hp[t][seat-1],hp[t][2-seat]],
                    "Guest HP or identity does not match host")
            applied.add(t)
        common.intersection_update(cameras(guest,seat,scenes,intervals,applied))
        common.intersection_update(corrections(guest,seat,states,keys,moved))
        guests[seat] = hud(guest, seat, intervals)
        if run.get("captions") or (guest/"caption.log").exists():
            require(guests[seat]["tick_bound"], "Missing current guest prompt trace")
            guests[seat].update(captions(guest,seat,intervals,applied))
    require(len(common)>=5, "Missing simultaneous local camera recovery and displacement")
    return dict(build=run["build"], begin=first, end=end, accepted=accepted,
                guests=guests, movement_edge=resumed, shared_motion_ticks=len(common))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    action = cli.add_mutually_exclusive_group(required=True)
    action.add_argument("--record", action="store_true")
    action.add_argument("--verify", type=Path)
    cli.add_argument("--entry-from", type=Path)
    cli.add_argument("--start", type=int, default=2720, help="First forward input in client frames")
    args = cli.parse_args()
    folder = args.verify
    if args.record:
        if not args.entry_from or not 2350 <= args.start <= 3100:
            cli.error("Use --entry-from PATH and a client start between 2350 and 3100")
        parent = ROOT/"buildlogs/evidence"
        parent.mkdir(parents=True, exist_ok=True)
        folder = Path(tempfile.mkdtemp(prefix="guide-guests-", dir=parent))
        print(folder, flush=True)
        asyncio.run(asyncio.wait_for(record(folder, args.entry_from, args.start), 190))
    print(json.dumps(verify(folder), indent=2))


if __name__=="__main__":
    main()
