"""Replay a private Plum_10 contact probe through two hidden native guests.

Run python -B -m qa.passenger_replay PATH after qa/ability_live.py --contact
Plum_10 --detach. Add --detach to the replay for the spectator checks.
Use --detach --gap to omit the last 12 complete pairs before death.
Only seat leases come from the new loopback relay. No
guest placement, attachment or gameplay inputs are injected.
"""
import argparse
import asyncio
from contextlib import suppress
import json
import math
import os
from pathlib import Path
import shutil
import tempfile

from net import server
from qa.rejoin_live import ROOT, launch, check


class Replay:
    level = "Plum_10"
    saved_tick = 0
    completion = None

    def __init__(self, first):
        self.first = first
        self.record = f"LEVEL {first} {self.level}\n".encode()

    def observe(self, kind, tick, line):
        pass


def samples(probe):
    rows = (probe/"interaction.log").read_text().splitlines()
    steps = {int(r[1]):int(r[2]) for r in map(str.split,rows)
             if r and r[0]=="LEVEL" and r[3]==Replay.level}
    frames, positions, riding = {}, {}, set()
    with (probe/"world.txt").open("rb") as stream:
        for line in stream:
            kind, t, *data = line.split()
            tick = int(t)
            if tick not in steps:
                continue
            frames.setdefault(tick, []).append(line)
            if kind==b"PLATFORM":
                for entry in data[1:]:
                    if entry.startswith(b"119,") and entry.endswith(b",R2"):
                        riding.add(tick)
            if kind==b"WORLD":
                for entry in data[4:]:
                    if entry.startswith(b"119,prune,BNT_ThePrune,"):
                        positions[tick] = tuple(map(float,entry.split(b",")[6:9]))
    check(len(riding)>=20 and riding<=positions.keys() and
          all(20<=steps[t]<120 for t in riding), "Missing or stale occupied support")
    check(all(frame[-1].startswith(b"WORLD ") and
              sum(row.startswith(b"STATE ") for row in frame)==1 for frame in frames.values()),
          "Incomplete host pair")
    return frames, positions, riding


async def replay(frames, root, logs):
    clean = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    ready = asyncio.get_running_loop().create_future()
    relay = asyncio.create_task(server.serve(root, 0, ready=ready.set_result, route=Replay(min(frames))))
    jobs = []
    try:
        port = await asyncio.wait_for(ready, 3)
        for i in range(2):
            env = dict(clean, OSO_PASSENGER_LOG=str(logs/f"guest-{i}.log"),
                       OSO_PLATFORM_LOG=str(logs/f"guest-{i}.platform"))
            jobs.append(launch(root/str(i),port,env))
        while True:
            if relay.done():
                relay.result()
            check(all(job.poll() is None for job in jobs), "Guest exited before joining")
            presence = (root/"presence.txt").read_bytes().split()
            if presence and presence[0]==b"3":
                break
            await asyncio.sleep(.04)
        with (root/"world.txt").open("ab", buffering=0) as out:
            first = min(frames)
            for tick, frame in frames.items():
                if relay.done():
                    relay.result()
                check(all(job.poll() is None for job in jobs), "Guest left during replay")
                # The standalone probe has no supervisor or OWNERS row.
                owners = b"OWNERS %d " % tick + b" ".join(presence[1:]) + b"\n"
                out.write(owners + b"".join(frame))
                await asyncio.sleep(.024 if tick-first<135 else .009)
        while any(job.poll() is None for job in jobs):
            if relay.done():
                relay.result()
            await asyncio.sleep(.1)
        check(all(job.returncode==0 for job in jobs), "Guest replay failed")
        for i in range(2):
            shutil.copyfile(root/str(i)/"commit",logs/f"guest-{i}.commit")
    finally:
        for job in jobs:
            if job.poll() is None:
                job.terminate()
                job.wait(timeout=5)
        relay.cancel()
        with suppress(asyncio.CancelledError):
            await relay


def death_window(frames, riding):
    """Require one full authoritative death and recovery, starting on release."""
    first = max(riding)+1
    for tick in range(first,max(frames)+1):
        state = {line.split()[0]:line.split()[2:] for line in frames.get(tick,())}
        check(b"LIFE" in state and b"WORLD" in state and b"MAXHP" in state,
              "Missing authoritative life or health record")
        dead = int(state[b"LIFE"][0])
        hp, maximum = int(state[b"WORLD"][1]), int(state[b"MAXHP"][1])
        if tick==first:
            check(any(x.startswith(b"119,") and x.endswith(b",R0")
                      for x in state.get(b"PLATFORM",[])[1:]),"No explicit host dismount")
        if dead==0:
            check(tick-first>=600 and hp==maximum>0, "Invalid spectator return")
            return first,tick
        check(dead==2 and hp==0 and maximum>0,"Contradictory host spectator state")
    raise RuntimeError("Missing host return")


def interrupt(frames, riding, first):
    """Drop complete updates, leaving all delivered host rows untouched."""
    missing = set(range(first-12,first))
    check(missing<=riding and missing<=frames.keys() and len(riding-missing)>=20,
          "Insufficient occupied host updates for interrupted replay")
    return {t:rows for t,rows in frames.items() if t not in missing}, riding-missing


def verify(logs, positions, riding, window=None, gap=False):
    results, common = {}, set(riding)
    if gap:
        check(window and window[0]-max(riding)==13,"Invalid interruption window")
    for i in range(2):
        confirmed, observed, seats, supported, dynamic, placed = (set() for _ in range(6))
        spectator = []
        detached = None
        commits = []
        for row in map(str.split,(logs/f"guest-{i}.commit").read_text().splitlines()):
            check(len(row)==5 and row[0]=="COMMIT" and row[3:]==[Replay.level,"0"],
                  "Guest changed level or reconnected")
            commits.append(int(row[1]))
            seats.add(int(row[2]))
        check(commits==sorted(set(commits)) and any(t in riding for t in commits)
              and commits[-1]>max(riding), "Missing guest commits across dismount")
        if gap:
            check(not any(max(riding)<t<window[0] for t in commits),"Guest received a dropped pair")
        for row in map(str.split,(logs/f"guest-{i}.platform").read_text().splitlines()):
            if row[1]=="119" and int(row[0]) in riding:
                tick=int(row[0])
                check(math.dist(tuple(map(float,row[2:5])),positions[tick])<.001,
                      "Platform differs from recorded host placement")
                placed.add(tick)
        for row in map(str.split,(logs/f"guest-{i}.log").read_text().splitlines()):
            if window and row[0]=="SPECTATOR":
                check(len(row)==7,"Invalid spectator readback")
                tick, seat, rider, previous, world, linked = map(int,row[1:])
                seats.add(seat)
                check(window[0]<=tick<window[1] and rider==2,"Wrong spectator or timeline")
                if gap and (not spectator or tick==spectator[0]):
                    check((previous,world,linked)==(119,0,1),
                          "Expected native link until a second fresh exclusion")
                else:
                    check(world==1 and linked==0,"Dead guest still attached")
                    check(previous==(119 if detached is None else 0),
                          "Expected one release of the original parent")
                    if detached is None:
                        if gap:
                            check(0<tick-spectator[0]<=8,"Stale recovery evidence")
                        detached=tick
                spectator.append(tick)
            if row[0]=="SUPPORT" and row[3:5]==["119","2"]:
                check(len(row)==7,"Missing native collision flags")
                seats.add(int(row[2]))
                tick, flags = map(int,row[5:])
                # Require grounded + mobile and no forced lock. A scripted
                # object with no base mechanics has no queued correction.
                if flags in (3,11):
                    supported.add(tick)
                    if flags==11:
                        dynamic.add(tick)
            if row[0]!="RIDE" or row[3]!="119":
                continue
            t, seat, _, mask, parents, rebased = map(int,row[1:7])
            check(t in riding and mask==2 and len(row)==13,"Unexpected host rider tag")
            seats.add(seat)
            if parents==2:
                observed.add(t)
            if rebased:
                check(parents==2 and all(math.dist(tuple(map(float,xyz)),positions[t])<.001
                      for xyz in (row[7:10],row[10:13])), "Mismatched rider history")
                confirmed.add(t)
        check(len(seats)==1 and len(observed)>=20,"Insufficient native samples")
        seat = seats.pop()
        contacts=observed & supported & placed
        check(dynamic & contacts <= confirmed,"Missing active mechanics correction")
        common &= contacts
        results[seat] = dict(observed=len(observed),rebased=len(confirmed),grounded_mobile=len(contacts))
        if window:
            first, back = window
            check(len(set(spectator))>=20 and spectator==sorted(spectator) and
                  spectator[0]-first<8 and back-spectator[-1]<=12 and commits[-1]>=back,
                  "Guest spectator samples do not cover death through return")
            results[seat].update(detached=detached, spectator_ticks=len(set(spectator)))
            if gap:
                results[seat].update(pending=spectator[0])
    check(set(results)=={1,2},"Missing native guest seat")
    check(len(common)>=20,"Guests lack shared native ground and mobile collision evidence")
    travel = math.dist(positions[min(common)],positions[max(common)])
    check(travel>1,"No motion over the shared contacts")
    results = dict(seats=results, common=len(common), travel=travel)
    return results


if __name__=="__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("probe",type=Path)
    cli.add_argument("--offline",type=Path)
    cli.add_argument("--detach",action="store_true",help="Require immediate release and no spectator attachment")
    cli.add_argument("--gap",action="store_true",help="With --detach, require release on second fresh host tick after loss")
    args = cli.parse_args()
    if args.gap and not args.detach:
        cli.error("--gap requires --detach")
    frames, positions, riding = samples(args.probe)
    window = death_window(frames,riding) if args.detach else None
    if args.gap:
        frames, riding = interrupt(frames,riding,window[0])
    logs = args.offline
    if not logs:
        logs = Path(tempfile.mkdtemp(prefix="passengers-",dir=ROOT/"buildlogs/evidence"))
        print("Evidence",logs,flush=True)
        with tempfile.TemporaryDirectory(prefix="oso-passenger-") as folder:
            asyncio.run(asyncio.wait_for(replay(frames,Path(folder),logs),90))
    result = verify(logs,positions,riding,window,args.gap)
    print(json.dumps(result),flush=True)
    if not args.offline:
        (logs/"result.json").write_text(json.dumps(dict(probe=args.probe.name,**result),indent=2))
