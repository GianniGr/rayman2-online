"""Count partial native tests conservatively. Never claim a campaign clear.

Only single-visit native host recordings qualify. A sample must have a
paired, untruncated first and second player frame. This measures exercise,
not success. Excludes short map sweeps, multi-map logs and manual reports.
"""
from pathlib import Path
import json
import re

ROOT = Path(__file__).resolve().parents[1]


def sample(lines, *, concurrency=False):
    pairs = active = scenes = 0
    simultaneous = distinct = longest = streak = 0
    previous_distinct = None
    last = -1
    state = keys = owners = scene = ()
    for line in lines:
        if not line.endswith(b"\n"):
            continue
        if line.startswith(b"STATE "):
            state = line.split()
        elif line.startswith(b"KEYS "):
            keys = line.split()
        elif line.startswith(b"OWNERS "):
            owners = line.split()
        elif line.startswith(b"SCENE "):
            scene = line.split()
        elif line.startswith(b"WORLD "):
            world = line.split(None, 6)
            if len(world)<6 or world[5]!=b"0" or len(state)!=9 or state[5]!=b"1":
                continue
            tick = world[1]
            if state[1]!=tick or int(tick)<=last or int(world[2])<0 or int(world[3])<0:
                continue
            if owners and (len(owners)!=6 or owners[1]!=tick or b"0" in owners[2:4]):
                continue
            last = int(tick)
            pairs += 1
            if len(scene)==3 and scene[1]==tick and scene[2]!=b"0":
                scenes += 1
            elif len(keys)>=4 and keys[1]==tick and any(int(x) for x in keys[2:4]):
                active += 1
                if concurrency and owners and len(scene)==3 and scene[1]==tick and scene[2]==b"0":
                    a,b = map(int,keys[2:4])
                    if a and b and owners[2]!=owners[3]:
                        simultaneous += 1
                        if a != b:
                            distinct += 1
                            identity = owners[2:4]
                            streak = streak+1 if previous_distinct==(last-1,identity) else 1
                            previous_distinct = last,identity
                            longest = max(longest,streak)
    stats = dict(paired=pairs, controls=active, scene=scenes)
    if concurrency:
        stats.update(simultaneous=simultaneous,distinct=distinct,longest_distinct=longest)
    return stats


def coverage(base):
    results = {}
    for folder in sorted(base.iterdir()):
        if (not folder.is_dir() or folder.name.startswith(("survey-", "diagnostic-"))
                or (folder/"DIAGNOSTIC-SYNTHETIC.txt").exists()):
            continue
        logs = list(folder.glob("*.world.log"))
        traces = list(folder.glob("*.trace"))
        if len(logs)!=1 or len(traces)!=1:
            continue
        visits = re.findall(rb"^VISIT \d+ (\w+)", traces[0].read_bytes(), re.M)
        if len(visits)!=1:
            continue
        name = visits[0].decode("ascii")
        with logs[0].open("rb") as stream:
            stats = sample(stream,concurrency=True)
        if stats["paired"] >= 100:
            results.setdefault(name, []).append(dict(folder=folder.name, **stats))
    return {k:dict(runs=len(v), most_controls=max(v,key=lambda x:x["controls"]),
                   most_simultaneous=max(v,key=lambda x:x["simultaneous"]),
                   most_distinct=max(v,key=lambda x:(x["distinct"],x["longest_distinct"])),
                   most_scene=max(v,key=lambda x:x["scene"])) for k,v in sorted(results.items())}


if __name__=="__main__":
    print(json.dumps(coverage(ROOT/"buildlogs/evidence"),indent=2))
