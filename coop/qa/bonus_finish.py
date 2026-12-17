"""Four loopback peers, two Bonux races and a fresh Mapmonde reload.

python -B -m qa.bonus_finish
python -B -m qa.bonus_finish --source DIR   # optional existing Bonux entry, copied
python -B -m qa.bonus_finish --audit DIR    # offline, no engine

Direct start selects the retail HP bonus. OSP2's World tuple is not proof of
adult HP persistence. Only an eligible incoming route can earn keys 962/963.
No campaign completion or graphical-client credit.
"""
import argparse
import asyncio
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import tempfile
from unittest.mock import patch

from campaign.compile_events import parse_trace, require
from net import host
from net.checkpoints import registered_world, valid_entry
from net.progress import Progress
from net.protocol import frame_key
from qa.bonus_live import DOWN, HUB_FRAMES, LEFT, Q, RIGHT, SPACE
from qa.checkpoint_live import world_fields
from qa.controls_live import ROOT, decode
from qa.hub_destination import host_frames
from qa.map_matrix import MatrixClient, REQUIRED, SUBSCRIBE
from qa.parallel_live import HOST, host_hash


BONUX_SHA = "35d9644b85b144207677754de9e71e8ccdd691b1506308e38d748c52ea0c3c07"
CELL, MASK = 30, 0x6  # one-based keys 962 and 963 in World[42]


def rewards(previous):
    # PC Levelbonux behavior 1 rule 2 (0x5bdb3): DSG 11, 12, 13.
    # Behavior 4 (0x5c983) grants these only on the first winning lap.
    if previous in (225, 215, 230):
        return "keys", "fill"
    if previous in (103, 41, 85):
        return "add", "keys"
    if previous in (80, 90, 75):
        return ("keys",)
    if previous in (165, 65, 205):
        return ("fill",)
    return ("add",)


class Probe:
    """Record common wire observations; check native causes separately."""
    def __init__(self, reload=False):
        self.reload = reload
        self.tick = self.arrival = 0
        self.owners = self.guests = self.hp = None
        self.guest_max = self.rebuilt_hp = self.rebuilt_at = None
        self.spaces = []
        self.keys = {0: 0}
        self.positions, self.cells = {}, {}

    def observe(self, rows):
        require(len(rows) == 4 and all(r == rows[0] for r in rows),
                f"Peer disagreement at {self.tick+1}")
        self.accept(rows[0])

    def accept(self, row):
        t, level, first, roster, owners, parts = row
        require(t == self.tick+1 and not REQUIRED-parts.keys(), f"Incomplete frame at {t}")
        self.tick = t
        frame = decode(t, parts)
        if self.owners is None:
            require(len(owners) == len(set(owners)) == 4 and min(owners) > 0, "Invalid owners")
            self.owners = tuple(owners)
        require(frame and roster == 15 and tuple(owners) == self.owners, f"Lost or replaced seat at {t}")
        require(all(parts[k] == ["0"] for k in ("LIFE", "SCENE", "EGATE")),
                f"Death, scene or encounter at {t}")
        require(all(math.isfinite(x) for p in frame.xyz for x in p), f"Invalid position at {t}")
        key, *guests = frame.held
        require(guests == [0, 0, 0] and key in (0, SPACE, RIGHT, LEFT, Q, DOWN),
                f"Unexpected controls at {t}")
        self.keys[t] = key
        if key == SPACE and self.keys[t-1] != SPACE:
            self.spaces.append(t)
        if "CELLS" in parts:
            require(len(parts["CELLS"]) == 45, f"Partial World at {t}")
            self.cells[t] = int(parts["CELLS"][CELL])
        if level.split("$")[0].lower() == "mapmonde":
            self.arrival = self.arrival or t
            require(first == self.arrival and not key and t in self.cells, f"Invalid hub frame at {t}")
            return
        require(not self.reload and not self.arrival and level.lower() == "bonux" and first == 1,
                f"Unexpected visit at {t}")
        world, extra = parts["WORLD"], parts["EXTRA"]
        hp = tuple(map(int, (world[1], extra[4], extra[9])))
        require(world[3] == "0", f"Truncated Bonux world at {t}")
        if t == 1:
            self.guests, self.hp = frame.xyz[1:], hp
            self.guest_max = int(extra[5])
            require(hp == (int(world[0]),)*3 and min(hp) > 3 and hp[0] <= self.guest_max,
                    f"Invalid initial adult or guest HP: {world[0]}, {hp}")
        else:
            require(world[0] == "3" and not any(s.startswith("13,") for s in world[4:]),
                    f"Missing or duplicated runner at {t}")
        require(int(extra[5]) == int(extra[10]) == self.guest_max, f"Changed guest HP limit at {t}")
        require(all(math.dist(a, b) < .2 for a, b in zip(self.guests, frame.xyz[1:])),
                f"Guest moved at {t}")
        before = self.rebuilt_hp or self.hp
        if hp != before:
            # DeadLoop clears Always; the new guests clone the rewarded
            # adult, not the 3-HP runner. Only provisionally accept a single
            # synchronized gain on the tick after the second Space edge.
            # native() must bind it to the actual reset and exact grant.
            require(self.rebuilt_at is None and len(self.spaces) == 2 and self.spaces[-1] == t-1
                    and hp == (hp[0],)*3 and before[0] < hp[0] and
                    hp[0] in (self.partial_heal(), self.guest_max),
                    f"Unexpected guest HP at {t}: {before} -> {hp}")
            self.rebuilt_at, self.rebuilt_hp = t, hp
        self.positions[t] = frame.xyz[0]

    def partial_heal(self):
        return min(self.guest_max, self.hp[0]+self.guest_max//2+1)


def receipts(folder, reload=False):
    probe = Probe(reload)
    world, = folder.glob("*.world.log")
    with world.open("rb") as stream, (folder/"receipts.jsonl").open() as rows:
        frames = host_frames(stream, 1, 0xffffffff)
        for line in rows:
            row = json.loads(line)
            probe.accept(row)
            parts, frame = row[-1], next(frames, {})
            if not probe.arrival:
                # The host publishes P1/P2 limits separately from EXTRA.
                maximum = probe.guest_max
                require(frame.get(b"MAXHP") == [str(maximum if probe.tick == 1 else 3).encode(),
                                               str(maximum).encode()],
                        f"Host HP limits disagree at {probe.tick}")
            require(tuple(map(int, frame.get(b"OWNERS", ()))) == probe.owners and
                    frame.get(b"LIFE", [])[:1] == [b"0"] and
                    all(frame.get(k.encode(), []) == [v.encode() for v in parts.get(k, [])]
                        for k in ("KEYS", "STATE", "EXTRA", "WORLD", "SCENE", "EGATE", "CELLS")),
                    f"Host and peers disagree at {probe.tick}")
    require(probe.arrival and probe.tick >= probe.arrival+HUB_FRAMES-1, "Short hub arrival")
    return probe


def clocks(path, level, start, end):
    """DeadLoop resets ulTrameNumber, but not the wire clock or native visit."""
    epochs = [{}]
    tick, last = start-1, 0
    with path.with_suffix(".interaction.log").open() as lines:
        for line in lines:
            if not line.startswith("LEVEL "):
                continue
            _, wire, local, name = line.split()
            local = int(local)
            if int(wire) > end:
                break
            if local < last:
                require(level == "bonux" and local == 1 and len(epochs) == 1, "Unexpected clock reset")
                epochs.append({})
                last = 0
            tick += 1
            require(int(wire) == tick and local > last and name.lower() == level,
                    f"Wrong native clock at {tick}")
            epochs[-1][local] = tick
            last = local
    require(tick == end and len(epochs) == (2 if level == "bonux" else 1), "Incomplete native clocks")
    return epochs


def timed(lines, epochs, *, edges=False):
    """Join each independent native stream to its own two clock epochs."""
    last = lap = 0
    for line in lines:
        fields = line.split()
        if edges and fields[0] == "BOUNDARY":
            pass  # Already in wire ticks.
        else:
            require(not edges or fields[0] in ("VISIT", "EDGE"), "Unexpected Bonux trace record")
            local = int(fields[1])
            lap += local < last
            require(lap < len(epochs) and local in epochs[lap], f"Unpaired AI frame {local}")
            fields[1] = str(epochs[lap][local])
            last = local
        yield fields
    require(lap == 1, "Missing in-place native replay")


def race_strokes(keys, moves, marker, strokes, idle):
    """Distinguish a restored held arrow from a second native stroke."""
    require(moves and moves[0][1] == RIGHT, "Non-alternating race input: expected Right first")
    accepted = [t for t, _ in moves if t < marker and t in strokes]
    for a, b in zip(accepted, accepted[1:]):
        require(keys[a] != keys[b], f"Non-alternating native strokes at {a}, {b}")
    restored = []
    for i, (t, key) in enumerate(moves[1:], 1):
        prev, prior = moves[i-1]
        if key != prior:
            continue
        # A transient neutral interval can split one hold into two KEYS
        # edges. Allow less than one mailbox lifetime (15 frames), bracketed
        # by accepted opposite strokes. Every neutral frame AND the restored
        # edge must show the runner's no-press, decelerating branch.
        gap = t
        while gap > prev and keys[gap-1] == 0:
            gap -= 1
        following = moves[i+1][0] if i+1 < len(moves) else None
        require(prev in strokes and following in strokes and following < marker and
                keys[following] != key and 0 < t-gap < 15 and
                all(u in idle and u not in strokes for u in range(gap, t+1)),
                f"Non-alternating race input at {prev}, {t}")
        restored.append(dict(previous=prev, neutral=[gap, t-1], resumed=t, next_stroke=following))
    return accepted, restored


def native(probe, src, previous):
    end = probe.arrival-1
    epochs = clocks(src, "bonux", 1, end)
    reset = epochs[1][1]
    with src.open() as lines:
        raw = "\n".join(" ".join(row) for row in timed(lines, epochs, edges=True))
    visit, = parse_trace(raw.encode())
    boundary = visit["boundary"]
    require(raw.startswith("VISIT ") and visit["level"].lower() == "bonux" and boundary and
            boundary["event"] == "EXIT" and boundary["tick"] == end and
            boundary["target"].lower() == "mapmonde", "Missing native Bonux exit")
    control, reflex, runner = [], [], []
    for _, t, (_, actor, family, model, channel, old, new) in visit["rows"]:
        if actor == 12:
            require((family, model) == (2, 11), "Wrong controller")
            (reflex if channel else control).append((t, old, new))
        if actor == 13:
            require((family, model, channel) == (10, 12, 0), "Wrong runner")
            runner.append((t, old, new))
    grant = rewards(previous)
    # 4->5 on the first lap is a loss. A win shows the reward sequence;
    # on replay DSG17 skips that sequence even on a second win.
    path = [1, 2, 3, 4, 12, 9, 6]
    for kind in grant:
        path.extend((8 if kind == "keys" else 7, 6))
    path.append(5)
    second = [1, 2, 11, 4, 5, 14, 13, 10]
    require([(a, b) for _, a, b in control] ==
            list(zip(path, path[1:])) + list(zip(second, second[1:])),
            f"Missing win, replay latch or exit menu: {control}")
    first, intro, start, win = [r[0] for r in control[:4]]
    ready, again, restart, run, finish, menu, release, confirm = [r[0] for r in control[-8:]]
    require(first == 1 and intro < start < win < ready < reset == again < restart <= run < finish <
            menu < release < confirm <= end, "Invalid race timing")
    require([(a, b) for _, a, b in reflex] == [(1, 3), (3, 2)]*2 + [(2, 1)] and
            reflex[0][0] == 1 < reflex[1][0] < intro and
            reflex[2][0] == reset < reflex[3][0] < restart and reflex[4][0] == menu,
            "Missing native menu reflex")
    keys = probe.keys
    presses = [(t, keys[t]) for t in range(1, end+1) if keys[t] and keys[t] != keys[t-1]]
    other = [(t, k) for t, k in presses if k not in (LEFT, RIGHT)]
    require([k for _, k in other] == [SPACE, SPACE, SPACE, Q, DOWN, SPACE], "Unexpected menu inputs")
    replay, choice = other[1][0], other[4][0]
    require([t for t, _ in other] == [intro, replay, restart, menu, choice, confirm] and
            ready < replay == reset-1 and release < choice < confirm and keys[run] == SPACE and
            keys[release-1] == Q and keys[release] == 0, "Unmatched native button edges")

    buttons, held, calls, checks, strokes, changes = [], set(), [], {}, set(), set()
    no_press, deceleration = set(), set()
    replay_prompt = False
    with src.with_suffix(".trace.ai").open() as lines:
        for level, wire, actor, rule, name, value in timed(lines, epochs):
            t, actor, rule = int(wire), int(actor), int(rule)
            require(level.lower() == "bonux", "Wrong AI level")
            if actor == 13 and name == "eFunc_MinimumReal" and value == "-1":
                # The retail stroke macro calls MinimumReal only on an
                # accepted alternating press. A queried button alone can fail.
                require(t not in strokes, f"Repeated acceleration at {t}")
                strokes.add(t)
            if actor == 13 and name == "eFunc_MaximumReal" and value == "-1":
                deceleration.add(t)
            if actor == 13 and name == "eCond_JustPressedBut" and value == "0":
                no_press.add(t)
            if actor == 13 and name == "eProc_ChangeOneCustomBit" and rule == 1:
                changes.add(t)
            if actor == 12 and rule == 1:
                if t == replay and name == "eCond_IsTimeElapsed" and value == "1":
                    replay_prompt = True
                if name == "eCond_PressedBut":
                    held.add((t, value))
                if name == "eCond_IsCustomBitSet" and t in (win, finish):
                    checks.setdefault(t, []).append(value)
            if name == "eCond_JustPressedBut" and value == "1":
                buttons.append((t, actor, rule))
            if name.startswith(("eProc_PlayerIsDead", "eProc_ChangeMap")) or name in (
                    "eProc_SetMainActor", "eProc_SetBooleanInArray", "eProc_AddHitPoints",
                    "eProc_SetHitPoints", "eProc_SetHitPointsInit"):
                if name.startswith(("eProc_PlayerIsDead", "eProc_ChangeMap")):
                    require((t, 12, 1) in buttons, "Native action before input")
                if name == "eProc_PlayerIsDead":
                    require(replay_prompt, "Replay before behavior 5 prompt")
                calls.append((t, actor, rule, name, value))
    require([(t, rule) for t, actor, rule in buttons if actor == 12] ==
            [(t, 2 if t == choice else 1) for t, _ in other] and
            {(start, "1"), (run, "1"), (release-1, "1"), (release, "0")} <= held,
            "Missing controller input evidence")
    awards = {"add": ["AddHitPoints"], "keys": ["SetBooleanInArray"]*2, "fill": ["SetHitPoints"]}
    expected = [(1, 2, "SetMainActor")]
    expected += [(win, 1, proc) for kind in grant for proc in awards[kind]]
    expected += [(replay, 1, "PlayerIsDead"), (reset, 2, "SetMainActor"),
                 (end, 1, "SetHitPointsInit"), (end, 1, "ChangeMap")]
    require(calls == [(t, 12, rule, "eProc_"+name, "-1") for t, rule, name in expected],
            f"Missing, late or repeated award, replay or exit: {calls}")
    if probe.rebuilt_at is not None:
        # DSG11 adds half maximum plus one (clamped); DSG13 fills.
        awarded = probe.guest_max if "fill" in grant else probe.partial_heal()
        require(probe.rebuilt_at == reset and ("add" in grant or "fill" in grant) and
                probe.rebuilt_hp == (awarded,)*3, "Guest HP gain does not match the native replay award")
    hits = [t for t, actor, _ in buttons if actor == 13]
    laps = []
    arrows = [(t, k) for t, k in presses if k in (RIGHT, LEFT)]
    require(all(start <= t < ready or run <= t < menu for t, _ in arrows), "Out-of-race arrows")
    require(hits == sorted(strokes) and strokes <= {t for t, _ in arrows} and
            all(start <= t <= win or run <= t <= finish for t in strokes),
            "Unmatched native button, acceleration or arrow echo")
    for begin, marker, stop in ((start, win, ready), (run, finish, menu)):
        require(checks.get(marker, [None])[0] == "1" and changes.intersection((marker-1, marker)),
                "Missing runner finish or opponent won")
        moves = [(t, k) for t, k in arrows if begin <= t < stop]
        require(moves and (moves[0][0] == start if begin == start else moves[0][0] <= begin+30),
                f"Missing initial race input at {begin}")
        accepted, restored = race_strokes(keys, moves, marker, strokes, no_press & deceleration)
        p = probe.positions
        travel = math.dist(p[begin], p[marker])
        require(any(begin <= t < marker and (a, b) == (1, 4) for t, a, b in runner) and
                len(accepted) >= 30 and travel > 50 and
                sum(.001 < math.dist(p[t], p[t+1]) < 2 for t in range(begin, marker)) >= 200,
                "Missing sustained runner strokes or motion")
        laps.append(dict(start=begin, win=marker, arrow_edges=len(moves), strokes=len(moves)-len(restored),
                         accepted=len(accepted), restored_holds=restored, distance=travel))
    return dict(laps=laps, grant=grant, replay=replay, reset=reset, menu=menu,
                choice=choice, confirm=confirm, exit_tick=end)


def saved(path, level, tick=None):
    game = host.Campaign(path, None, inspect=True)
    info = host.recovery_report(path, game)
    require(game.level.lower() == level and info["campaign"] == "campaign" and
            info.get("entry") == "primary" and not info["tick"] and not info["pending_ledger"]
            and not info["completed"], "Missing primary campaign entry or unexpected checkpoint")
    slot = Progress.for_campaign(path, game.revision)
    raw = slot.entry.read_bytes()
    require(slot.entry_sha256 == hashlib.sha256(raw).hexdigest() and valid_entry(raw, level, tick)
            and registered_world(raw), "Wrong destination, tick or World transfer")
    return game, raw


def applied(lines, level, raw):
    require(len(lines) == 6 and lines[0].lower() == "entry "+level and
            lines[3] == "APPLIED 1", f"Missing pre-actor {level} application")
    for i, phase in ((1, 1), (4, 2)):
        for line, kind in zip(lines[i:i+2], (b"FLAGS", b"CELLS")):
            require(frame_key(line.encode()+b"\n") == (kind, phase), "Incomplete pre-actor World")
    fields = world_fields(raw)
    flags = [int.from_bytes(fields[i][-1], "little") for i in (6, 20, 45, 46, 49, 50, 67)]
    values = [int.from_bytes(fields[f"42[{i}]"][-1], "little") for i in range(45)]
    require(lines[4].split()[2:] == list(map(str, flags)) and
            lines[5].split()[2:] == list(map(str, values)), "Reload differs from saved World")
    return int(lines[2].split()[2+CELL]), values[CELL]


def audit(folder):
    race, reload = folder/"race", folder/"reload"
    probe, fresh = receipts(race), receipts(reload, True)
    src, dst = sorted(race.glob("*.trace"))
    hub, = reload.glob("*.trace")
    for path, sample in ((dst, probe), (hub, fresh)):
        visit, = parse_trace(path.read_bytes())
        require(visit["level"].lower() == "mapmonde" and not visit["boundary"], "Wrong hub visit")
        clocks(path, "mapmonde", sample.arrival, sample.tick)
    game, raw = saved(folder/"campaign.json", "mapmonde", probe.arrival-1)
    require(game.previous.lower() == "bonux" and game.entry, "Missing Bonux transfer")
    previous = game.entry[0]
    arrival = (race/"entry-update.log").read_text().splitlines()
    if (folder/"source").exists():
        origin, incoming = saved(folder/"source/campaign.json", "bonux")
        _, baseline = applied(arrival[:6], "bonux", incoming)
        arrival = arrival[6:]
        require(game.campaign_id == origin.campaign_id and game.revision == origin.revision+1 and
                origin.entry and origin.entry[:2] == game.entry[:2] and baseline == probe.cells[1],
                "Unrelated or changed Bonux entry")
    else:
        require(game.revision == 2 and previous == 0 and
                tuple(v.lower() for v in game.visited) == ("bonux", "mapmonde"), "Wrong direct start")
    report = native(probe, src, previous)
    win = report["laps"][0]["win"]
    initial = probe.cells[1]
    earned = MASK if "keys" in report["grant"] else 0
    expected = initial | earned
    for t in range(1, probe.tick+1):
        if t in (report["exit_tick"], report["replay"]) and t not in probe.cells:
            continue  # World registration may close on an engine boundary.
        require(probe.cells.get(t) == (initial if t < win else expected),
                f"Premature, missing or lost World reward at {t}")
    require(set(fresh.cells.values()) == {expected}, "Fresh peers lost the reward")
    for run, lines in ((race, arrival), (reload, (reload/"entry-update.log").read_text().splitlines())):
        require((run/"checkpoint-state.entry").read_bytes() == raw, "Wrong staged entry")
        default, restored = applied(lines, "mapmonde", raw)
        require(restored == expected and not (default & earned & ~initial), "Unproven reward transfer")
    # The registered hero is not the 3-HP main actor or a hub cursor. Keep
    # actual survey readings separate from the controller's procedure calls.
    health, level = {}, ""
    with (race/"survey.log").open() as stream:
        for line in stream:
            fields = line.split()
            if fields[0] == "SURVEY":
                _, level, phase = fields
            elif fields[0] == "HEALTH" and level.lower() == "bonux" and fields[2:4] == ["1", "0"]:
                health[phase] = int(fields[4])
    hp_bonus = "add" in report["grant"] or "fill" in report["grant"]
    gain = health["DEPARTURE"]-health["ENTRY"] if {"ENTRY", "DEPARTURE"} <= health.keys() else None
    return dict(report, players=4, diagnostic=True, owners=probe.owners, guest_hp=probe.hp,
                guest_hp_after_replay=probe.rebuilt_hp or probe.hp, guest_hp_change_tick=probe.rebuilt_at,
                shared_ticks=probe.tick, reload_ticks=fresh.tick, revision=game.revision,
                adult_hp=health, hp_change_through_replay=gain,
                hp_persistence="unproven" if hp_bonus else "not applicable",
                world_42_cell_30=[initial, expected],
                persisted_new_keys=[k for k in (962, 963) if (expected ^ initial) & (1 << ((k-1)%32))])


async def play(engine, args, folder, reload):
    peers, probe, sender = [], Probe(reload), None
    command = 0
    loop = asyncio.get_running_loop()
    last_sent = None
    try:
        while not args.port:
            if engine.done():
                await engine
                raise RuntimeError("Host stopped before listen")
            await asyncio.sleep(.02)
        for seat in range(1, 5):
            peer = await MatrixClient.connect(f"127.0.0.1:{args.port}", claim=True)
            peers.append(peer)
            require(peer.slot == seat and peer.token, "Wrong seat")
            peer.writer.write(SUBSCRIBE+b"CELLS\n")
            await peer.writer.drain()

        async def send_driver():
            nonlocal last_sent
            last_sent = loop.time()
            await peers[0].send_extended(command)

        async def heartbeat():
            while True:
                # Rapid direction changes already refresh P1's mailbox.
                if last_sent is None or loop.time()-last_sent >= .04:
                    await send_driver()
                for peer in peers[1:]:
                    await peer.send_extended(0)
                await asyncio.sleep(.04)

        async def hold(key, count=1, *, consecutive=False):
            nonlocal command
            if key != command:
                command = key
                await send_driver()
            deadline = probe.tick+count+30
            remaining = count
            while remaining:
                if sender.done():
                    await sender
                rows = await asyncio.gather(*(peer.snapshot() for peer in peers))
                probe.observe(rows)
                stream.write(json.dumps(rows[0], separators=(",", ":"))+"\n")
                require(probe.tick <= deadline, f"No echo for {key} at {probe.tick}")
                if probe.keys[probe.tick] == key:
                    remaining -= 1
                elif consecutive:
                    remaining = count

        async def race(replay):
            # Tail flushed native controller edges solely to time inputs.
            # A missing input sample disarms oso_bonus_input. Switching
            # arrows never rearms it. Release after each pair, requiring
            # consecutive zeros so one invalid poll cannot end the hold.
            last = probe.tick+4800
            cycle = ((RIGHT, 1), (LEFT, 1), (0, 2))
            step = 0
            while probe.tick < last:
                await hold(*cycle[step], consecutive=True)
                step = (step+1) % len(cycle)
                for line in trace:
                    if line.split()[2:] == ["Bonux", "12", "2", "11", "0", "4", "5"]:
                        require(replay, f"Opponent finished first (native {line.split()[1]}, "
                                        f"common tick {probe.tick})")
                        return
                    if line.split()[2:] == ["Bonux", "12", "2", "11", "0", "4", "12"]:
                        require(not replay, "Replay repeated award sequence")
                        return
            raise RuntimeError("No native finish")

        sender = asyncio.create_task(heartbeat())
        with (folder/"receipts.jsonl").open("x") as stream:
            if not reload:
                await hold(0, 48)
                await hold(SPACE, 8)
                await hold(0, 710)
                src, = folder.glob("*.trace")
                with src.open() as trace:
                    await race(False)
                    for _ in range(240):
                        await hold(0, 8)
                        if any(line.split()[2:] == ["Bonux", "12", "2", "11", "0", "6", "5"]
                               for line in trace):
                            break
                    else:
                        raise RuntimeError("No post-award replay prompt")
                    await hold(0, 610)  # Behavior 5's 9000 ms gate.
                    await hold(SPACE)
                    await hold(0, 48)
                    await hold(SPACE, 12)  # 2 -> 11, held Space starts the replay.
                    await race(True)
                for key, ticks in ((0, 60), (Q, 10), (0, 16), (DOWN, 8), (0, 16), (SPACE, 1)):
                    await hold(key, ticks)
            await hold(0, HUB_FRAMES+20)
            require(probe.arrival and probe.tick >= probe.arrival+HUB_FRAMES-1, "No shared hub")
    finally:
        if sender:
            sender.cancel()
            await asyncio.gather(sender, return_exceptions=True)
        await asyncio.gather(*(peer.close() for peer in peers), return_exceptions=True)


async def session(folder, reload):
    run = folder/("reload" if reload else "race")
    run.mkdir()
    args = host.parse_args(["--story", "--level", "Bonux", "--players", "4", "--capacity", "4",
                            "--port", "0", "--bind", "127.0.0.1", "--campaign", str(folder/"campaign.json"),
                            "--record-world", "--trace-dir", str(run)])
    original = host.engine_environment

    def watch(*a, **kw):
        return dict(original(*a, **kw), OSO_AI_WATCH="12,13", OSO_ENTRY_TRACE="1",
                    OSO_SAVE_SURVEY=str(run/"survey.log"), OSO_INPUT_AUDIT=str(run))

    closed = asyncio.Event()
    with host.campaign_writer(args.campaign), patch.object(host, "engine_environment", watch), \
            patch.dict(os.environ, OSO_INPUT_AUDIT=str(run)):
        engine = asyncio.create_task(host.session(run, args, closed))
        try:
            await asyncio.wait_for(play(engine, args, run, reload), 90 if reload else 420)
        finally:
            closed.set()
            await engine


async def record(source):
    digest = host_hash(HOST)
    config = json.loads((ROOT/"patched/local.json").read_text(encoding="utf-8-sig"))
    retail = Path(config["gog"]).parent/"Data/World/Levels/Bonux/Bonux.sna"
    require(hashlib.sha256(retail.read_bytes()).hexdigest() == BONUX_SHA, "Unrecognized Bonux scripts")
    evidence = ROOT/"buildlogs/evidence"
    evidence.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix="diagnostic-bonux-finish-", dir=evidence))
    print("Evidence", folder, flush=True)
    if source:
        # Only the private copy is ever handed to the campaign writer.
        origin, _ = saved(source/"campaign.json", "bonux")
        require(origin.entry and origin.previous, "Expected an existing Bonux arrival")
        snapshot = folder/"source"
        snapshot.mkdir()
        for path in source.glob("campaign.json*"):
            if path.is_file() and not path.name.endswith(".lock"):
                shutil.copyfile(path, snapshot/path.name)
                shutil.copyfile(snapshot/path.name, folder/path.name)
        copied, _ = saved(snapshot/"campaign.json", "bonux")
        require(copied.snapshot == origin.snapshot, "Source changed during copy")
    await session(folder, False)
    saved(folder/"campaign.json", "mapmonde")
    await session(folder, True)
    require(host_hash(HOST) == digest, "Host changed during diagnostic")
    report = dict(audit(folder), host_sha256=digest, bonux_sha256=BONUX_SHA)
    (folder/"result.json").write_text(json.dumps(report, indent=2))
    print("PASS Bonux races and World reload", report)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument("--audit", type=Path, help="Recheck captured evidence offline")
    mode.add_argument("--source", type=Path, help="Copy a directory's existing Bonux campaign.json and sidecars")
    options = cli.parse_args()
    if options.audit:
        print(json.dumps(audit(options.audit), indent=2))
    else:
        asyncio.run(record(options.source))
