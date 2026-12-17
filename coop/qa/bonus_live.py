"""Direct Bonux start with four loopback peers. No earned campaign credit.

python -B -m qa.bonus_live
python -B -m qa.bonus_live --audit PATH_TO_CAPTURE
"""
import argparse
import asyncio
import json
import math
import tempfile
from pathlib import Path
from unittest.mock import patch

from campaign.compile_events import parse_trace, require
from net import host
from qa.controls_live import ROOT, decode
from qa.hub_destination import host_frames
from qa.map_matrix import MatrixClient, REQUIRED, SUBSCRIBE
from qa.parallel_live import HOST, host_hash


SPACE, RIGHT, LEFT, Q, DOWN = 32, 8, 4, 4096, 2
STROKES = (RIGHT, LEFT)*6
# Press Space while behavior 2 is still listening, before its automatic
# dismissal. Let the intro camera run before starting the runner. Durations
# are measured in common echoed frames, not wall time or packets sent.
PLAN = [(0, 48), (SPACE, 8), (0, 710)]
for stroke in STROKES:
    PLAN.extend(((stroke, 5), (0, 5)))
PLAN.extend(((Q, 10), (0, 16), (DOWN, 8), (0, 16), (SPACE, 1)))
HUB_FRAMES = 60


class Probe:
    def __init__(self):
        self.tick = self.step = self.duration = self.arrival = 0
        self.release = None
        self.last_key = 0
        self.owners = self.guests = self.health = None
        self.pulses = []
        self.positions = {}

    @property
    def command(self):
        return PLAN[self.step][0] if self.step < len(PLAN) else 0

    def observe(self, rows):
        require(len(rows) == 4 and all(r == rows[0] for r in rows), f"Peer disagreement at {self.tick+1}")
        return self.accept(rows[0])

    def accept(self, row):
        tick, level, first, roster, owners, parts = row
        require(tick == self.tick+1 and not REQUIRED-parts.keys(), f"Gap or incomplete snapshot at {tick}")
        self.tick = tick
        owners = tuple(owners)
        if self.owners is None:
            require(len(owners) == len(set(owners)) == 4 and min(owners) > 0, "Invalid seat owners")
            self.owners = owners
        frame = decode(tick, parts)
        require(frame and roster == 15 and owners == self.owners, f"Lost or replaced seat at {tick}")
        require(all(parts[k] == ["0"] for k in ("LIFE", "SCENE", "EGATE")),
                f"Death, scene or encounter hold at {tick}")
        require(all(math.isfinite(v) for p in frame.xyz for v in p), f"Invalid position at {tick}")
        key, *guests = frame.held
        require(guests == [0, 0, 0], f"Guest input at {tick}")
        if level.split("$", 1)[0].lower() == "mapmonde":
            # The hub has 0/0 navigation cursors, not playable Rayman HP.
            require(self.step == len(PLAN), "Left Bonux before menu confirmation")
            self.arrival = self.arrival or tick
            require(first == self.arrival, "Unexpected hub restart")
            return tick >= self.arrival+HUB_FRAMES-1

        require(level.lower() == "bonux" and first == 1 and not self.arrival, "Unexpected map or restart")
        world, extra = parts["WORLD"], parts["EXTRA"]
        require(world[3] == "0", f"Truncated Bonux world at {tick}")
        hp = tuple(map(int, (world[1], extra[4], extra[9])))
        if self.guests is None:
            self.guests, self.health = frame.xyz[1:], hp
        # STATE[0:3] and WORLD[0] follow native MainActor, which changes
        # from adult to baby. Only P2-P4 should be parked throughout.
        require(hp == self.health and min(hp) > 3, f"Lost adult guest HP at {tick}")
        if tick == 1:
            require(int(world[0]) > 3, "Missing initial adult")
        else:
            require(world[0] == "3" and not any(e.startswith("13,") for e in world[4:]),
                    f"Missing or duplicated shared runner at {tick}")
        require(all(math.dist(a, b) < .2 for a, b in zip(self.guests, frame.xyz[1:])),
                f"Guest moved or fell at {tick}")
        self.positions[tick] = frame.xyz[0]
        require(key == self.command or (not self.duration and key == self.last_key),
                f"Unexpected P1 echo {key} at {tick}")
        if key == self.command and self.step < len(PLAN):
            if not self.duration and key:
                self.pulses.append((tick, key))
            if self.last_key == Q and key == 0:
                self.release = tick
            self.duration += 1
            if self.duration == PLAN[self.step][1]:
                self.step += 1
                self.duration = 0
        self.last_key = key
        return False


def native(probe, visit, events, clock):
    """Correlate native behavior changes with the actual P1 press edges."""
    end = probe.arrival-1
    boundary = visit["boundary"]
    require(visit["level"].lower() == "bonux" and boundary and boundary["event"] == "EXIT"
            and boundary["tick"] == end and boundary["target"].lower() == "mapmonde",
            "Missing native Bonux -> Mapmonde boundary")
    require([key for _, key in probe.pulses] == [SPACE, *STROKES, Q, DOWN, SPACE],
            "Unexpected race or menu inputs")
    intro, *strokes, menu, choice, confirm = [t for t, _ in probe.pulses]
    release = probe.release
    require(release and menu < release < choice < confirm <= end, "Premature departure")
    control, reflex, runner = [], [], []
    for _, local, key in visit["rows"]:
        _, actor, family, model, channel, old, new = key
        if actor == 12:
            require((family, model) == (2, 11), "Wrong Bonux controller")
            (reflex if channel else control).append((local, old, new))
        if actor == 13:
            require((family, model, channel) == (10, 12, 0), "Wrong baby runner")
            runner.append((local, old, new))
    require([(a, b) for _, a, b in control] ==
            [(1, 2), (2, 3), (3, 4), (4, 14), (14, 13), (13, 10)],
            f"Missing native intro, race or menu sequence: {control}")
    require(control[0][0] == clock[1] and control[1][0] == clock[intro] and
            control[2][0] == clock[strokes[0]] and control[3][0] == clock[menu] and
            control[4][0] == clock[release] and control[5][0] == clock[confirm],
            "Controller transitions do not match button echoes")
    require([(a, b) for _, a, b in reflex] == [(1, 3), (3, 2), (2, 1)] and
            reflex[0][0] == clock[1] and clock[1] < reflex[1][0] < clock[intro] and
            reflex[-1][0] == clock[menu],
            "Missing controller menu reflex")
    require(runner and runner[0][1:] == (1, 4) and clock[strokes[0]] <= runner[0][0] < clock[menu],
            "Missing native runner startup")
    calls, buttons, held, swaps = [], [], set(), []
    previous = 0
    for line in events:
        level, local, actor, rule, name, value = line.split()
        local, actor, rule = int(local), int(actor), int(rule)
        require(level.lower() == "bonux" and previous <= local <= clock[end], "Unexpected AI visit")
        previous = local
        if name in ("eProc_ChangeMap", "eProc_ChangeMapNoAutosave"):
            require((clock[confirm], 12, 1) in buttons, "ChangeMap before native confirmation")
            calls.append((local, actor, rule, name, value))
        if name == "eProc_SetMainActor":
            swaps.append((local, actor, rule))
        require(not name.startswith("eProc_PlayerIsDead"), "Unexpected native replay")
        if value == "1" and name == "eCond_JustPressedBut":
            buttons.append((local, actor, rule))
        if actor == 12 and rule == 1 and name == "eCond_PressedBut":
            held.add((local, value))
    require(swaps == [(clock[1], 12, 2)], "Missing or repeated native main actor swap")
    require(calls == [(clock[end], 12, 1, "eProc_ChangeMap", "-1")], "Wrong or premature ChangeMap")
    require((clock[strokes[0]], "1") in held and (clock[release-1], "1") in held and
            (clock[release], "0") in held, "Missing native start or Q release")
    # Behavior 13 initializes option zero; a single Down toggles to one.
    # Only option one with Escape released can take the 13 -> 10 edge.
    require([(t, rule) for t, actor, rule in buttons if actor == 12] ==
            [(clock[intro], 1), (clock[menu], 1), (clock[choice], 2), (clock[confirm], 1)],
            "Missing or repeated controller input or menu selection")
    runner_hits = {t for t, actor, _ in buttons if actor == 13 and t >= runner[0][0]}
    accepted = [t for t in strokes if clock[t] in runner_hits]
    require(any(all(t in accepted for t in strokes[i:i+4]) for i in range(len(strokes)-3)),
            "No alternating native runner input")
    p = probe.positions
    travel = math.dist(p[strokes[1]], p[menu-1])
    moving = sum(.001 < math.dist(p[t], p[t+1]) < 2 for t in range(strokes[1], menu-1))
    require(travel > 1 and moving >= 8, "Runner did not move during strokes")
    return dict(intro=intro, strokes=strokes, runner_buttons=accepted, runner_distance=travel,
                menu=menu, release=release, choice=choice, option=1, confirm=confirm, exit_tick=end,
                arrival=probe.arrival, owners=probe.owners, guest_hp=probe.health, shared_ticks=probe.tick)


def audit(folder):
    probe = Probe()
    with (folder/"receipts.jsonl").open() as receipts:
        for line in receipts:
            probe.accept(json.loads(line))
    require(probe.arrival and probe.tick >= probe.arrival+HUB_FRAMES-1, "Short shared hub arrival")
    src, dst = sorted(folder.glob("*.trace"))
    visit, = parse_trace(src.read_bytes())
    hub, = parse_trace(dst.read_bytes())
    require(hub["level"].lower() == "mapmonde" and not hub["boundary"], "Wrong native destination")
    clock = {}
    for path, level in ((src, "bonux"), (dst, "mapmonde")):
        last = 0
        with path.with_suffix(".interaction.log").open() as stream:
            for line in stream:
                if not line.startswith("LEVEL "):
                    continue
                _, wire, local, name = line.split()
                tick, local = int(wire), int(local)
                if tick > probe.tick:
                    break
                require(tick == len(clock)+1 and local > last and name.lower() == level and
                        (tick < probe.arrival) == (path == src), f"Wrong native clock at {tick}")
                clock[tick] = last = local
    require(len(clock) == probe.tick, "Truncated native clocks")
    world, = folder.glob("*.world.log")
    with world.open("rb") as stream, (folder/"receipts.jsonl").open() as receipts:
        seen = 0
        for seen, (line, frame) in enumerate(zip(receipts, host_frames(stream, 1, probe.tick)), 1):
            parts = json.loads(line)[-1]
            require(tuple(map(int, frame.get(b"OWNERS", ()))) == probe.owners and
                    all(frame.get(k.encode()) == [v.encode() for v in parts[k]]
                        for k in ("KEYS", "STATE", "EXTRA", "WORLD", "SCENE", "EGATE")) and
                    frame.get(b"LIFE", [])[:1] == [b"0"],
                    f"Host and peers disagree at {seen}")
        require(seen == probe.tick, "Truncated host snapshots")
    with src.with_suffix(".trace.ai").open() as events:
        report = native(probe, visit, events, clock)
    game = host.Campaign(folder/"campaign.json", None, inspect=True)
    require(game.revision == 2 and game.level.lower() == "mapmonde" and game.previous.lower() == "bonux",
            "Missing saved Bonux transfer")
    return dict(report, revision=game.revision, players=4, diagnostic=True)


async def play(engine, args, folder):
    peers, sender, probe = [], None, Probe()
    try:
        while not args.port:
            if engine.done():
                await engine
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        for seat in range(1, 5):
            peer = await MatrixClient.connect(f"127.0.0.1:{args.port}", claim=True)
            peers.append(peer)
            require(peer.slot == seat and peer.token, "Unexpected seat assignment")
            peer.writer.write(SUBSCRIBE)
            await peer.writer.drain()

        async def heartbeat():
            while True:
                for peer in peers:
                    await peer.send_extended(probe.command if peer.slot == 1 else 0)
                await asyncio.sleep(.04)

        sender = asyncio.create_task(heartbeat())
        with (folder/"receipts.jsonl").open("x") as stream:
            for _ in range(2200):
                if sender.done():
                    await sender
                rows = await asyncio.gather(*(peer.snapshot() for peer in peers))
                done = probe.observe(rows)
                stream.write(json.dumps(rows[0], separators=(",", ":"))+"\n")
                if done:
                    return
        raise RuntimeError(f"No common Mapmonde arrival; echoed pulses: {probe.pulses}")
    finally:
        if sender:
            sender.cancel()
            await asyncio.gather(sender, return_exceptions=True)
        await asyncio.gather(*(peer.close() for peer in peers), return_exceptions=True)


async def record():
    digest = host_hash(HOST)
    evidence = ROOT/"buildlogs/evidence"
    evidence.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-bonux-", dir=evidence))
    print("Evidence", folder, flush=True)
    stop = folder/"stop"
    args = host.parse_args(["--story", "--level", "Bonux", "--players", "4", "--capacity", "4",
                            "--bind", "127.0.0.1", "--port", "0", "--campaign", str(folder/"campaign.json"),
                            "--trace-dir", str(folder), "--record-world", "--stop-file", str(stop)])
    original = host.engine_environment

    def watch(*a, **kw):
        return dict(original(*a, **kw), OSO_AI_WATCH="12,13")

    with patch.object(host, "engine_environment", watch):
        engine = asyncio.create_task(host.run(args))
        try:
            await asyncio.wait_for(play(engine, args, folder), 150)
        finally:
            stop.touch()
            await engine
    require(host_hash(HOST) == digest, "Host changed during diagnostic")
    report = dict(audit(folder), host_sha256=digest)
    (folder/"result.json").write_text(json.dumps(report, indent=2))
    print("PASS native Bonux", report)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--audit", type=Path, help="Recheck an existing capture without starting the host")
    args = cli.parse_args()
    if args.audit:
        print(json.dumps(audit(args.audit), indent=2))
    else:
        asyncio.run(record())
