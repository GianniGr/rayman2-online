"""Verify that P1 and three early joiners can move independently after map entry.

python -B qa/intro_live.py --level Learn_10:1520 --level Rodeo_10:1360
python -B qa/intro_live.py --join-ticks 18 36 54 --handoff 240 --level Water_10

Handoff ticks are probe windows, not assertions about cinematic event IDs.
"""
import argparse
import asyncio
import json
import os
from pathlib import Path
import re
import subprocess as sp
import sys
import tempfile
import time

if __package__:
    from .controls_live import Client, DIRECTIONS, Exercise, IDLE, Peer, ROOT, check, motion
else:
    from controls_live import Client, DIRECTIONS, Exercise, IDLE, Peer, ROOT, check, motion


# Recorded opening sequences finish at ticks 1488 and 1328. Leave a short
# settling window before requesting control. Other maps can override 240.
OPENINGS = {"learn_10": 1520, "rodeo_10": 1360}


class Intro(Exercise):
    async def play(self, address, report):
        self.tasks.append(asyncio.create_task(self.send()))
        level, handoff = report["level"], report["handoff"]
        for slot, target in enumerate([0, *report["join_ticks"]], 1):
            if target:
                await self.wait(lambda: min(self.ticks()) >= target,
                                f"Waiting for P{slot} join window", 45 + target / 30)
            client = await Client.connect(address, claim=True)
            peer = Peer(client, level)
            self.peers.append(peer)
            check(client.slot == slot, f"Expected P{slot}, received P{client.slot}")
            client.writer.write(b"ACTIVE\nEXTRA\nKEYS\n")
            await client.writer.drain()
            self.tasks.append(asyncio.create_task(peer.receive()))
        await self.wait(lambda: min(self.ticks()) >= handoff, "Missing handoff", 20 + handoff / 30)
        check(all(p.client.level and p.client.level.lower() == level.lower() for p in self.peers),
              "Missing level confirmation")
        # Test all four even if one of them is stuck. Retain every attempted
        # direction, including attempts blocked by the local level geometry.
        for index in range(4):
            attempts = []
            report["motion"].append(attempts)
            for offset in range(4):
                await self.hold(IDLE, 24)
                direction = DIRECTIONS[(index + offset) % 4]
                buttons = tuple(direction if i == index else 0 for i in range(4))
                trial = motion(await self.hold(buttons, 24), index)
                attempts.append(trial)
                if trial["moved"]:
                    break
            print(level, f"P{index+1}", trial, flush=True)
        await self.hold(IDLE, 12)

    async def close(self):
        for task in self.tasks:
            task.cancel()
        await asyncio.gather(*self.tasks, return_exceptions=True)
        await asyncio.gather(*(p.client.leave() for p in self.peers), return_exceptions=True)


def audit(folder, report):
    """Correlate socket motion with host-side owner, input and animation data."""
    path, = folder.glob("*.world.log")
    keys, owners, dead, scenes = {}, {}, {}, {}
    channels = dict(KEYS=keys, OWNERS=owners, LIFE=dead, SCENE=scenes)
    with path.open() as stream:
        for row in stream:
            kind, tick, *values = row.split()
            if kind in channels:
                channels[kind][int(tick)] = list(map(int, values))
    handoff = report["handoff"]
    joined = [next((t for t, ids in owners.items() if ids[i]), None) for i in range(4)]
    report["joined"] = joined
    report["scene_ticks_before_handoff"] = sum(bool(v[0]) for t,v in scenes.items() if t < handoff)
    check(all(t and t < handoff for t in joined), f"Missing early join {joined}")
    report["scenes_at_join"] = [scenes[t][0] for t in joined]
    if report["level"].lower() in OPENINGS:
        check(all(report["scenes_at_join"]) and len(set(report["scenes_at_join"])) == 1
              and not scenes[handoff][0], "Joins missed the opening or handoff preceded its end")
    check(all(t >= target for t,target in zip(joined[1:], report["join_ticks"])),
          f"Unexpected early owner {joined}")
    initial = owners[max(joined)]
    check(len(set(initial)) == 4 and 0 not in initial, f"Bad initial owners {initial}")
    report["clips_before_handoff"] = [
        sorted({v[8+i] >> 16 for t,v in keys.items() if joined[i] <= t < handoff})
        for i in range(4)]
    report["clips_at_join"] = [keys[t][8+i] >> 16 for i,t in enumerate(joined)]
    report["hero_clips_at_join"] = [keys[t][8] >> 16 for t in joined]
    movement, = folder.glob("*.movement.log")
    pad = {}
    with movement.open() as stream:
        for row in stream:
            tag, step, seat, gen, level, wanted, bound, active, *_ = row.split()
            check(tag == "MOVE1" and level.lower() == report["level"].lower(),
                  "Unexpected movement record")
            pad[int(step), int(seat)] = (int(gen), int(wanted), int(bound), int(active))
    for attempts in report["motion"]:
        for trial in attempts:
            i = trial["seat"]-1
            first, last = trial["ticks"]
            ticks = range(first, last+1)
            trial["clips"] = sorted({keys[t][8+i] >> 16 for t in ticks})
            masks = [trial["mask"] if j == i else 0 for j in range(4)]
            for t in ticks:
                check(owners[t] == initial and not dead[t][0] and not scenes[t][0],
                      f"Owner, death or scene changed at tick {t}")
                check(keys[t][:4] == masks, f"Host input mismatch at tick {t}")
            if i:
                # MOVE1 is sampled just before the actor step. Align on the
                # center of the held interval to avoid either transition.
                samples = [pad[t,i+1] for t in range(first+3,last-2) if (t,i+1) in pad]
                trial["pad_samples"] = len(samples)
                check(len(samples) == last-first-5 and len({s[0] for s in samples}) == 1 and
                      all(wanted == active == masks[i] and bound & active
                          for gen,wanted,bound,active in samples),
                      f"Unconfirmed P{i+1} IPT delivery at {first}-{last}")
    failed = [i+1 for i, attempts in enumerate(report["motion"]) if not attempts[-1]["moved"]]
    check(len(report["motion"]) == 4 and not failed, f"No independent movement on {failed}")


async def run_private(folder, level, scenario_type, report, frames, timeout, rules=None, *,
                      test_death=None, capacity=4, return_audit=False):
    """Run a local probe and isolate any diagnostic event rules."""
    env = {k:v for k,v in os.environ.items() if not k.startswith(("OSO_", "R2_REGRESS_"))}
    if return_audit:
        env["OSO_RETURN_AUDIT"] = "1"
    if test_death is not None:
        check(type(test_death) is int and test_death in (1, 2), "Unknown death scenario")
        env["OSO_TEST_DEATH"] = str(test_death)
    log = folder / "host.log"
    with tempfile.TemporaryDirectory(prefix="oso-intro-") as tmp:
        stop = Path(tmp) / "stop"
        extra = []
        if rules:
            path = Path(tmp) / "diagnostic.rules"
            path.write_text(rules, encoding="ascii")
            extra = ["--rules", str(path)]
        with log.open("wb") as stream:
            host = sp.Popen([sys.executable, "-B", "net/host.py", "--bind", "127.0.0.1",
                             "--port", "0", "--players", "1", "--capacity", str(capacity), "--level", level,
                             "--campaign", str(Path(tmp)/"campaign.json"), "--frames", str(frames),
                             "--trace-dir", str(folder), "--record-world", "--stop-file", str(stop), *extra],
                            cwd=ROOT, env=env, stdin=sp.DEVNULL, stdout=stream, stderr=sp.STDOUT,
                            creationflags=sp.CREATE_NO_WINDOW)
        scenario = scenario_type(host, [])
        try:
            deadline = time.monotonic() + 15
            while True:
                check(host.poll() is None and time.monotonic() < deadline, "Missing READY")
                ready = re.search(rb"^READY (\d+)\r?$", log.read_bytes(), re.M)
                if ready:
                    break
                await asyncio.sleep(.05)
            await asyncio.wait_for(scenario.play(f"127.0.0.1:{int(ready[1])}", report), timeout)
        finally:
            stop.touch()
            await scenario.close()
            deadline = time.monotonic() + 25
            while host.poll() is None and time.monotonic() < deadline:
                await asyncio.sleep(.1)
            if host.poll() is None:
                sp.run(["taskkill.exe", "/PID", str(host.pid), "/T", "/F"],
                       creationflags=sp.CREATE_NO_WINDOW, timeout=6, check=False)
                host.wait(timeout=3)
                raise RuntimeError("Host exceeded clean shutdown deadline")
        check(host.returncode == 0, f"Host exited with {host.returncode}")


async def probe(folder, level, handoff, joins):
    report = dict(level=level, handoff=handoff, join_ticks=joins, motion=[], passed=False)
    try:
        await run_private(folder, level, Intro, report, handoff+4000, 100 + handoff / 30)
        audit(folder, report)
        report["passed"] = True
        print("PASS", level, "joins", report["joined"], "handoff", handoff, flush=True)
    except Exception as error:
        report["error"] = repr(error)
        print("FAIL", level, repr(error), flush=True)
    finally:
        (folder/"intro.json").write_text(json.dumps(report, indent=2, allow_nan=False))
    return report["passed"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--level", action="append", help="Repeat LEVEL or LEVEL:HANDOFF")
    parser.add_argument("--join-ticks", type=int, nargs=3, default=[18, 36, 54])
    parser.add_argument("--handoff", type=int, help="Override the tick to start control checks")
    args = parser.parse_args()
    levels = []
    for spec in args.level or ["Learn_10", "Rodeo_10", "Water_10"]:
        if not re.fullmatch(r"[a-zA-Z0-9_]{1,15}(:[1-9][0-9]{0,3})?", spec):
            parser.error("Expected LEVEL or LEVEL:HANDOFF")
        level, _, tick = spec.partition(":")
        default = OPENINGS.get(level.lower(), 240) if args.handoff is None else args.handoff
        handoff = int(tick or default)
        a,b,c = args.join_ticks
        if level.lower() == "menu" or not 0 < a < b < c < handoff <= 9999:
            parser.error("Use a playable map and 0 < P2 < P3 < P4 < handoff <= 9999")
        levels.append((level,handoff))
    check(os.name == "nt", "Windows native build required")
    root = ROOT / "buildlogs/evidence"
    root.mkdir(exist_ok=True, parents=True)
    failed = []
    for level,handoff in levels:
        folder = Path(tempfile.mkdtemp(prefix="intro-"+level+"-", dir=root))
        print("Intro evidence", folder, flush=True)
        if not asyncio.run(probe(folder, level, handoff, args.join_ticks)):
            failed.append(level)
    check(not failed, f"Failed intro probes {failed}")


if __name__ == "__main__":
    main()
