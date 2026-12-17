"""Fresh four-socket Water_20 slide and falling-ice diagnostic.

python -B -m qa.temple_ice --record
python -B -m qa.temple_ice --capture buildlogs/evidence/diagnostic-temple-ice-...
python -B -m qa.temple_ice --record --synthetic-grapple
python -B -m qa.temple_ice --capture DIRECTORY --synthetic-grapple

Only --record launches. The default admits no entry or restore. The explicit
control uses grapple_live's disposable single-ability entry, never a campaign
save. Only diagnostic_passed can succeed there. Neither mode proves an
earned unlock, mask or exit.
"""
import argparse
import asyncio
from collections import defaultdict
import json
import math
import os
from pathlib import Path
import re
import shutil
import struct
import tempfile
from unittest.mock import patch

from campaign import temple_profiles
from net import checkpoints as cp
from qa import grapple_live, temple_route as route
from qa.grapple_script import require
from qa.projectile_heading import MODEL, trajectories
from qa.shell_flight import SEATS, changes, hp, pose, rows


TICKS = 4800
CHAIN = (25, 24, 26, 27, 28)
ICE = (516.571, -277.135, -410.954)
FIRE = 32
JUMP = route.JUMP
SWING = (65, 66)
CONTROL = "synthetic-temple-ice-1095"
MARK = "SYNTHETIC-GRAPPLE-1095.txt"
SCOPE = "synthetic Water_20 grapple 1095; local encounter only, no campaign credit"


def clip(frame):
    return int(frame["KEYS"][8]) >> 16


def active_points(frame):
    result = {}
    for token in frame["WORLD"][4:]:
        fields = token.split(",")
        uid = int(fields[0])
        if uid in (*CHAIN, 23, 38) and int(fields[3]) & 0x17 == 6:
            result[uid] = tuple(map(float, fields[6:9]))
    return result


class Pilot(route.Pilot):
    """Run the original slide unchanged. Only the script-linked hero climbs.

    All decisions use this socket's previous WORLD bundle, never a host
    log, a local clock or another player's input history. The caller ticks
    every three frames. R15 reached Lum 25 from the early platform jump.
    """
    diagnostic = "temple-ice"
    logs = ("SHOT", "AIM", "COMBAT", "HURT", "INCOMING")

    def __init__(self, seat):
        super().__init__(seat)
        self.events = []
        self.target = 0
        self.attempt = 0
        self.phase = "wait"
        self.since = 0
        self.low = None

    def enter(self, phase, t, p):
        self.phase, self.since = phase, t
        self.events.append(dict(tick=t, phase=phase, xyz=p,
                                target=CHAIN[self.target] if self.target < len(CHAIN) else 38))

    def summary(self):
        return dict(super().summary(), arena=self.events)

    def command(self, t, frame):
        if self.seat != 1 or not self.arrived:
            return super().command(t, frame)
        p, *guests = pose(frame)
        x, y, z = p
        if (self.phase == "stop" or frame["SCENE"] != ["0"] or frame["EGATE"] != ["0"]
                or int(frame["LIFE"][0]) or min(hp(frame)[:4]) <= 0):
            return 0
        actors = active_points(frame)
        cells = frame.get("CELLS")
        if not cells or int(cells[36]) & 32 or 23 not in actors or 38 not in actors:
            return 0
        boss, ice = actors[23], actors[38]
        if self.phase == "wait":
            # r13: 23 stands at x=487 through the intro. Its westward
            # pursuit, not the hint or an arbitrary global tick, starts us.
            if (t-self.arrived < 180 or boss[0] >= 475 or
                    any(math.dist(q, route.MARKER) > 5 for q in guests)):
                return 0
            self.enter("run", t, p)
        final = self.target == len(CHAIN)
        if (self.target and math.dist(p, route.WP7) < 2) or (not final and ice[2] < ICE[2]-.25):
            self.enter("stop", t, p)
            return 0
        if final:
            age = t-self.since
            if age < 42:
                fire = (18 <= age < 33 and ice[2] >= ICE[2]-.25
                        and math.dist(boss[:2], ice[:2]) < 8)
                return route.steer(p, ice) | (JUMP if age < 12 else 0) | (FIRE if fire else 0)
            # B9 can wait indefinitely for ground or hero behavior 8. Glide
            # back towards 28 after firing, then try to hook it from the
            # east side. Do not jump off this tether; let B9 detach P1.
            if clip(frame) in SWING or 28 not in actors:
                return 0
            back = route.steer(p, actors[28])
            if age < 72:
                return back | JUMP
            return back | (FIRE if 78 <= age < 90 or 111 <= age < 123 else 0)

        # A swing clip is a steering cue only. Audit the projectile, anchor,
        # hero controller, actual arc and independent jump release below.
        if (self.phase == "flight" and self.target < len(CHAIN)
                and clip(frame) in SWING and t-self.since >= 24):
            self.enter("swing", t, p)
            self.low = z
        if self.phase == "swing":
            self.low = min(self.low, z)
            anchor = actors.get(CHAIN[self.target])
            if not anchor:
                return 0
            final = self.target == len(CHAIN)-1
            aim = ice if final else actors.get(CHAIN[self.target+1])
            if not aim:
                return 0
            direction = route.steer(p, aim)
            # Leave on the far, rising side. On the last Lum keep swinging
            # to draw 23 east before committing to the longer ice shot.
            if (clip(frame) not in SWING or t-self.since < 39 or x < anchor[0]+2
                    or z < max(self.low+5, anchor[2]-1)
                    or (final and math.dist(boss[:2], ice[:2]) >= 8)):
                return direction
            self.target += 1
            self.enter("flight", t, p)
            return direction | JUMP

        if self.phase == "return":
            if x > 368.7 or abs(y-route.WP7[1]) > .8:
                return route.steer(p, route.WP7)
            if t-self.since < 66 or abs(z-route.MARKER[2]) > .3:
                return 0
            self.enter("run", t, p)
        aim = actors.get(CHAIN[self.target])
        if not aim:
            return 0
        direction = route.steer(p, aim)
        locked = not int(cells[34]) & 0x40
        if self.phase == "run":
            # R15 jumped at x=369.75, fired on the rise and passed within
            # .068 of 25. Use that run-up with power too: a late jump at
            # 373.5 eats four units of rope before the shot even launches.
            if x < 369.5:
                return direction
            self.attempt += 1
            self.enter("flight", t, p)
        age = t-self.since
        if not self.target and age >= 81 and x < 376 and z > -476:
            self.enter("return" if self.attempt < 3 else "stop", t, p)
            return 0
        # Keep the same launch line, but carry eastward momentum into a
        # possible attachment. Brake a locked probe before the 375.61 lip.
        if not self.target and locked and x >= 373:
            direction = 0
        lead = (21, 15, 27)[self.attempt-1] if not self.target else 21
        return direction | (JUMP if age < 12 else 0) | (FIRE if lead <= age < lead+12 else 0)


def record(ticks=TICKS, *, synthetic_grapple=False):
    temple_profiles.verify()
    if synthetic_grapple:
        return record_control(ticks)
    return route.record(ticks, pilot_type=Pilot)


def check_control_entry(entry):
    """Only the fixed seven flags and 45 cells, with no placement or scalars."""
    require(cp.valid_entry(entry, route.MAP, 1) and entry.startswith(b"OSP2")
            and entry[cp.HEADER.size:cp.HEADER.size+8] == struct.pack("<II", 0, 52),
            "Invalid synthetic grapple entry")
    fields = route.world_fields(entry)
    keys = [6, 20, 45, 46, 49, 50, 67, *(f"42[{i}]" for i in range(45))]
    require(set(fields) == set(keys) and cp.registered_awards(entry) == {1095}
            and tuple(int.from_bytes(fields[k][-1], "little") for k in keys)
            == grapple_live.NATIVE_FLAGS + grapple_live.CONTROL_WORDS,
            "Expected only the synthetic grapple ability")


def control_entry():
    # The existing single-ability fixture is Learn_40-specific. Reuse its
    # entire registered payload verbatim under a fresh destination envelope.
    # No path, profile, bit number or saved data is accepted from a caller.
    with tempfile.TemporaryDirectory(prefix="oso-intro-") as tmp:
        root = Path(tmp)
        grapple_live.stage_grapple_control(root/"campaign.json")
        seed = (root/"entry/checkpoint-state.entry").read_bytes()
    require(cp.valid_entry(seed, "Learn_40", 1), "Invalid grapple control seed")
    body = cp.HEADER.pack(b"OSP2", route.MAP.encode(), 1, 0, 0, 0, 0) + seed[cp.HEADER.size:-4]
    entry = body + cp.checksum(body).to_bytes(4, "little")
    check_control_entry(entry)
    return entry


async def control_session(work, folder, ticks):
    require(work.name.startswith("oso-temple-control-") and not any(work.iterdir())
            and Path(os.environ["OSO_PROFILE"]) == work/"profile"
            and (folder/MARK).read_text() == SCOPE+"\n", "Expected an empty private grapple control")
    entry = control_entry()
    args = route.host.parse_args(["--level", route.MAP, "--players", "4", "--capacity", "4",
                                  "--port", "0", "--frames", str(ticks), "--pause-budget", "0",
                                  "--trace-dir", str(folder), "--record-world"])
    ready = asyncio.get_running_loop().create_future()
    args.on_ready = ready.set_result
    closed = asyncio.Event()
    server = asyncio.create_task(route.host.session(work, args, closed))
    peers, tasks = [], []
    try:
        await asyncio.wait((server, ready), return_when=asyncio.FIRST_COMPLETED)
        if server.done():
            await server
            raise RuntimeError("Host stopped before listen")
        # Checkpoints initializes (and clears) its mailbox before listen.
        # Stage once, before the first claim, while the host awaits four peers.
        with (work/"checkpoint-state.entry").open("xb") as out:
            out.write(entry)
        for seat in SEATS:
            peer = await route.Client.connect(f"127.0.0.1:{ready.result()}", claim=True)
            peers.append(peer)
            require(peer.slot == seat and peer.token, "Wrong seat or missing claim")
        tasks = [asyncio.create_task(route.stream(peer, folder, ticks, Pilot)) for peer in peers]
        await asyncio.gather(server, *tasks)
    finally:
        closed.set()
        for task in tasks:
            task.cancel()
        await asyncio.gather(server, *tasks, return_exceptions=True)
        await asyncio.gather(*(peer.close() for peer in peers), return_exceptions=True)


def record_control(ticks):
    require(180 <= ticks <= 7200, "Use 180..7200 ticks")
    plan = dict(mode="synthetic", diagnostic=CONTROL, synthetic_grapple_bit=1095,
                level=route.MAP, ticks=ticks, players=4, host=route.host_hash(route.HOST),
                sna=route.SHA, retail_actors=route.layout(), axis=route.AXIS, watch=route.WATCH)
    base = route.ROOT/"buildlogs/evidence"
    base.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix=f"diagnostic-{CONTROL}-", dir=base))
    print(SCOPE, folder, flush=True)
    (folder/MARK).write_text(SCOPE+"\n")
    (folder/"route.json").write_text(json.dumps(plan, indent=2))
    clean = {k: v for k, v in os.environ.items() if not k.upper().startswith(("OSO_", "R2_"))}
    with tempfile.TemporaryDirectory(prefix="oso-temple-control-") as tmp:
        work = Path(tmp)
        clean.update(OSO_PROFILE=str(work/"profile"), OSO_AI_WATCH=route.WATCH, OSO_WATER_TRACE="1",
                     OSO_INPUT_AUDIT=str(folder), OSO_MAP_LOG="1", OSO_ENTRY_TRACE="1",
                     OSO_PASSENGER_LOG=str(folder/"support.log"))
        for name in Pilot.logs:
            clean[f"OSO_{name}_LOG"] = str(folder/f"{name.lower()}.log")
        try:
            with patch.dict(os.environ, clean, clear=True):
                asyncio.run(asyncio.wait_for(control_session(work, folder, ticks), 120+ticks/15))
        finally:
            for name in ("game.log", "maps.txt", "entry-update.log", "checkpoint.log", "checkpoint.txt",
                         "checkpoint-state.bin", "checkpoint-state.log", "checkpoint-state.entry",
                         "transition.txt", "wipe.txt", "campaign-rules-error.txt"):
                if (work/name).is_file():
                    shutil.copyfile(work/name, folder/name)
    require(route.host_hash(route.HOST) == plan["host"], "Host changed during diagnostic")
    return folder


def flight_log(trace, clock, frames, actors, start, report):
    """Match native direct allocations by slot AND serial, not slot alone.

    The pool has its own serial space; join its first PLACE by slot/tick.
    SHOT leases are native actor leases, not necessarily relay generations.
    """
    shots = report["shots"] = []
    live = {}
    tracks = trajectories(trace.parent)
    for kind, level, local, event, slot, serial, parent, seat, lease, flag, family, model in rows(
            trace.parent/"shot.log"):
        if level != route.MAP:
            continue  # process boot (Menu)
        slot, serial, lease = int(slot), int(serial), int(lease)
        if event == "ALLOC" and (family, model) == MODEL and parent == "0":
            t = clock[int(local)]
            require(kind == "SHOT" and seat == flag == "1" and lease == report["actor_leases"][1]
                    and serial > 0 and slot not in live and all(s["serial"] != serial for s in shots),
                    f"Foreign or reused direct shot at {t}")
            require(t > start and any(int(frames[u]["KEYS"][0]) & FIRE
                                      for u in range(max(start, t-12), t+1)), f"No P1 fire for shot at {t}")
            track = tracks.get((slot, t), [])
            near = {}
            for uid in (*CHAIN, 38):
                distances = [(round(math.dist(xyz, actors[u][uid]["xyz"]), 3), u)
                             for u, xyz in track if u in actors and uid in actors[u]]
                if distances:
                    near[uid] = min(distances)
            continuous = bool(len(track) >= 2 and math.dist(track[0][1], pose(frames[t])[0]) < 5
                              and all(b == a+1 and math.dist(p, q) < 2
                                      for (a, p), (b, q) in zip(track, track[1:])))
            shot = dict(launch=t, slot=slot, serial=serial, lease=lease, nearest=near,
                        samples=len(track), continuous=continuous, end=None,
                        last_place=track[-1][0] if track else None)
            live[slot] = shot
            shots.append(shot)
        elif slot in live:
            shot = live.pop(slot)
            require(kind == "SHOT" and event == "RELEASE" and seat == "1" and parent == "0"
                    and (serial, lease) == (shot["serial"], shot["lease"]),
                    "Unmatched projectile release")
            shot["end"] = clock[int(local)]
            require(shot["end"] > shot["launch"] and (shot["last_place"] or 0) <= shot["end"],
                    "Invalid projectile lifetime")
    return shots


def grapples(trace, clock, frames, points, actors, report):
    impacts = report["grapple_impacts"] = []
    path = trace.with_suffix(".impact.log")
    if path.exists():
        for kind, level, local, actor, family, model, event, priority, owner, accepted in rows(path):
            if level == route.MAP and event in ("GWRITE", "GREAD"):
                require(kind == "IMPACT" and (family, model, priority, owner) == ("9", "17", "10", "1")
                        and int(actor) in CHAIN, "Foreign grapple collider")
                impacts.append((clock[int(local)], int(actor), event, int(accepted)))
    edges = defaultdict(list)
    anchors = set()
    for r in rows(trace):
        if r[0] != "EDGE":
            continue
        uid = int(r[3])
        if uid >= 65537 and r[4:6] == ["5", "5"]:
            edges[uid-65537].append((clock[int(r[1])], *map(int, r[6:])))
        if uid in CHAIN and r[4:] == ["9", "17", "1", "1", "2"]:
            anchors.add((clock[int(r[1])], uid))
    swings = report["swings"] = []
    hero = report["edges"][1]
    for t, uid, event, ok in impacts:
        if event != "GWRITE":
            continue
        lum = actors[t].get(uid)
        require(ok == 1 and lum and (lum["family"], lum["model"], lum["state"]) ==
                ("Lums", "BNT_grappinable", "active")
                and any(t <= u <= t+10 and (a, e, v) == (uid, "GREAD", 1) and (u, a) in anchors
                        for u, a, e, v in impacts), f"No Lum {uid} acknowledgement")
        candidates = [s for s in report["shots"] if s["end"] and s["launch"] < t < s["end"]
                      and (t, 0, 2, 4) in edges[s["slot"]] and (t, 0, 4, 3) in edges[s["slot"]]]
        require(len(candidates) == 1, f"No unique attachment at {uid}")
        shot = candidates[0]
        end = shot["end"]
        near, at = shot["nearest"].get(uid, (999, 0))
        require(shot["continuous"] and near < 4 and abs(at-t) <= 3
                and all(any(u == t and r == k and b == 8 for u, r, a, b in hero) for k in (0, 1)),
                f"Missing linked P1 grapple at {uid}")
        if swings and uid == swings[-1]["anchor"] == 28:
            require("return_hook" not in report and swings[-1]["release"] < shot["launch"]
                    and any(a == 9 and b == 2 and t <= u <= end+3 for u, r, a, b in report["edges"][23]),
                    "Unmatched B9 return hook")
            report["return_hook"] = dict(attached=t, serial=shot["serial"], release=end)
            continue
        require(end-t >= 25 and end+10 in frames, f"Short swing at {uid}")
        clips = [clip(frames[u]) for u in range(t+1, end)]
        low = min(points[u][0][2] for u in range(t, end))
        require(sum(c in SWING for c in clips) >= .8*len(clips)
                and points[end][0][0]-points[t][0][0] > 6 and points[end][0][2]-low > 5
                and points[t][0][2]-low > 2, f"No swing arc at {uid}")
        require(any((u, 0, 8, 25) in hero and (u, 1, 8, 16) in hero for u in range(end-1, end+4))
                and any(int(frames[u]["KEYS"][0]) & JUMP and not int(frames[u-1]["KEYS"][0]) & JUMP
                        for u in range(end-4, end+2)) and points[end+10][0][2] > points[end][0][2]+.5,
                f"No controlled release at {uid}")
        require(not swings or (swings[-1]["release"] < t and
                               CHAIN.index(swings[-1]["anchor"]) < CHAIN.index(uid)), "Out of order swing")
        swings.append(dict(anchor=uid, serial=shot["serial"], attached=t, low=low, release=end))


def script(trace, clock, report):
    calls = defaultdict(list)
    for _, local, actor, rule, node, value in rows(trace.with_suffix(".trace.ai")):
        if actor in ("23", "38") and int(local) in clock:
            calls[clock[int(local)], int(actor), int(rule)].append((node, int(value)))
    report["ice_hits"] = [t for (t, a, r), seq in calls.items()
                          if (a, r) == (38, 1) and ("eCond_HitByCollider", 1) in seq]
    report["body_writes"] = [t for (t, a, r), seq in calls.items()
                             if (a, r) == (23, 1) and ("eProc_SetBooleanInArray", -1) in seq]
    return calls


def defeat(frames, points, actors, water, calls, report):
    start = report["intro"]["complete"]
    edges = report["edges"]
    ice = [(t, a, b) for t, r, a, b in edges[38] if not r]
    body = [(t, a, b) for t, r, a, b in edges[23] if not r][4:]
    require(ice and ice[0][1:] == (2, 6), "Ice 38 never armed")
    require(report["swings"], "No verified grapple; 1095 set but no linked Lum attachment and release")
    require([s["anchor"] for s in report["swings"]] == list(CHAIN), "Incomplete native Lum chain")
    require(len(ice) >= 2 and ice[1][1:] == (6, 1), "No armed ice fall")
    armed, drop = ice[0][0], ice[1][0]
    require(armed < drop and start < drop and drop in report["ice_hits"], "Missing ice collider")
    shots = [s for s in report["shots"] if report["swings"][-1]["release"] < s["launch"] < drop
             and s["continuous"] and 38 in s["nearest"] and s["nearest"][38][0] < 6
             and 0 <= drop-s["nearest"][38][1] <= 10]
    require(len(shots) == 1, "Missing P1 flight near ice 38")
    report["drop"] = dict(armed=armed, tick=drop, nearby_serial=shots[0]["serial"])
    require([e[1:] for e in ice[2:]] == [(1, 5), (5, 3)], "Missing ice contact or 1->4 miss")
    contact, settle = ice[2][0], ice[3][0]
    branch = calls[contact, 38, 1]
    require(drop <= contact <= settle and branch[:3] == [
        ("eFunc_DistanceXYToPerso", -1), ("eCond_Lesser", 1), ("eProc_ChangeOneCustomBit", -1)]
        and min(math.dist(actors[t][23]["xyz"][:2], actors[t][38]["xyz"][:2])
                for t in (contact-1, contact)) < 8.01, "Unconfirmed ice contact")
    report["contact"] = contact
    report["contact_geometry"] = dict(ice=actors[contact][38]["xyz"], body=actors[contact][23]["xyz"],
                                      drop_z=actors[drop][38]["xyz"][2]-actors[contact][38]["xyz"][2])
    path = [e[1:] for e in body]
    require(path[-3:] == [(3, 9), (9, 2), (2, 5)] and path[:-3] == [(3, 4), (4, 3)]*((len(path)-3)//2)
            and [start]+[e[0] for e in body] == sorted([start]+[e[0] for e in body]),
            "Missing guardian 3->9->2->5")
    nine, two, five = [e[0] for e in body[-3:]]
    require(contact <= nine <= two < five and ("eCond_IsCustomBitSet", 1) in calls[nine, 23, 1]
            and all(math.dist(points[t-1][0], points[t][0]) <= 4 for t in range(start+1, two))
            and any(p["tick"] == two and p["p1_to_wp7"] < 1 for p in report["placements"]),
            "Missing guardian reaction or linked hero reset")
    key = report["world_keys"][1158]
    require(len(key) == 2 and key[1][1] is True, "Missing World 1158 clear->set")
    kill = key[1][0]
    require(five <= kill <= len(frames)-15 and settle <= kill and report["body_writes"] == [kill]
            and int(frames[kill]["CELLS"][36]) ^ int(frames[kill-1]["CELLS"][36]) == 32,
            "Wrong World write or short release")
    sequence = [n for n, value in calls[kill, 23, 1] if value == -1 and n in (
        "eProc_ChangeComport", "eProc_ChangeComportReflex", "eProc_SetBooleanInArray", "eProc_KillPerso")]
    require(sequence == ["eProc_ChangeComport", "eProc_ChangeComportReflex",
                         "eProc_SetBooleanInArray", "eProc_KillPerso"]
            and (kill, 0, 21, 2) in edges[1] and (kill, 1, 2, 4) in edges[1],
            "Missing B5 hero return, setter or KillPerso")
    off = []
    for t in range(min(armed, start), len(frames)+1):
        b, i = actors[t].get(23), actors[t].get(38)
        if t >= start:
            require(b and (b["family"], b["model"]) == ("garde_tfeu", "STN_ouodeugwod")
                    and b["flags"] & 0x17 == (6 if t < kill else 3), f"Invalid guardian state at {t}")
        if t >= armed:
            require(i and (i["family"], i["model"]) == ("stalac_glace", "STN_Aglagla"),
                    f"Missing ice at {t}")
            if not i["flags"] & 0x17:
                off.append(t)
            require(i["flags"] & 0x17 == (0 if off else 6), f"Culled or reactivated ice at {t}")
    require(off and max(two, settle) <= off[0] <= five, "Missing ice deactivation in fade")
    events = report["temple_events"]
    if events:
        require(len(events) == 5 and events[:4] == [(start, "BEGIN", 15), (contact, "CONTACT", 15),
                (kill, "KEY", 15), (kill, "DEACTIVATED", 15)] and events[4][1:] == ("END", 15)
                and events[4][0] > kill, "Incomplete or inconsistent TEMPLE observer")
    require(all(water[t, s][5] and frames[t]["SCENE"] == frames[t]["EGATE"] == ["0"]
                for t in range(kill+1, kill+16) for s in SEATS)
            and all(int(frames[kill+15]["SAMPLES"][2*s-1]) > int(frames[kill+1]["SAMPLES"][2*s-1])
                    for s in SEATS), "No stable four-peer control after B5")
    report["defeat"] = dict(reaction=nine, reset=two, ice_off=off[0], fade_complete=five,
                            key_and_kill=kill, controlled_through=kill+15, observer=bool(events))


def finish(trace, clock, frames, points, actors, water, report, *, synthetic=False):
    if "intro" not in report or "checkpoint" not in report:
        return  # the shared verifier has already reported the failed milestone
    start = report["intro"]["complete"]
    save = report["checkpoint"]["checkpoint"]
    require(save <= start, "Late checkpoint")
    saved = route.world_fields((trace.parent/"checkpoint-state.bin").read_bytes())
    word = int.from_bytes(saved["42[34]"][-1], "little")
    report["grapple_bit"] = bool(word & 64)
    # Even stripping the entry files and relabeling the manifest must not
    # promote the known synthetic opening tuple to a fresh direct capture.
    require(synthetic or tuple(map(int, frames[1]["CELLS"])) != grapple_live.CONTROL_WORDS,
            "Synthetic grapple opening in strict audit")
    require(word == int(frames[save]["CELLS"][34])
            and report["world_keys"][1095] == [(1, report["grapple_bit"])],
            "Unexpected grapple progress")
    require(report["world_keys"][1112] == [(1, False)], "Unexpected mask progress")
    ticks = range(start, len(frames)+1)
    report["closest_xy"] = min(((round(math.dist(actors[t][23]["xyz"][:2], actors[t][38]["xyz"][:2]), 3), t)
                                for t in ticks if 23 in actors[t] and 38 in actors[t]), default=None)
    report["p1_peak"] = max((points[t][0][2], t) for t in ticks)
    report["fire"] = [t for t, down in changes((t, bool(int(frames[t]["KEYS"][0]) & FIRE))
                                               for t in ticks) if down]
    calls = script(trace, clock, report)
    require(report["fire"], "No applied P1 fire after intro")
    shots = flight_log(trace, clock, frames, actors, start, report)
    require(shots, "Fire input without a direct P1 projectile")
    approaches = report["first_lum_approaches"] = []
    for shot in shots:
        distance, t = shot["nearest"].get(CHAIN[0], (math.inf, None))
        if shot["continuous"] and distance < 4 and actors[t][CHAIN[0]]["state"] == "active":
            approaches.append(dict(serial=shot["serial"], tick=t, distance=distance,
                                   continued=shot["last_place"] >= t+12))
    first = shots[0]["launch"]
    jumps = [t for t in report["players"][1]["jump_presses"] if start < t < first]
    require(jumps and any(water[t, 1][3] for t in range(jumps[-1]-3, jumps[-1]+1))
            and not water[first, 1][3] and points[first][0][2] > points[jumps[-1]-1][0][2]+.5,
            "Unverified P1 platform jump and airborne shot")
    report["takeoff"] = dict(jump=jumps[-1], launch=first, xyz=points[first][0])
    grapples(trace, clock, frames, points, actors, report)
    # oso_grapple_gate vetoes a locked World even with a stale hero DSG 99.
    # A set bit merely permits the native check; it never proves attachment.
    require(report["grapple_bit"], "No verified grapple: World 1095 clear (cell 34 bit 6); "
            "the linked hero's mask-8 probe is gated")
    defeat(frames, points, actors, water, calls, report)


def verify_control(folder, frames, result):
    check_control_entry((folder/"checkpoint-state.entry").read_bytes())
    expected = [["ENTRY", route.MAP]]
    for phase, words in enumerate((grapple_live.NATIVE_WORDS, grapple_live.CONTROL_WORDS), 1):
        if phase == 2:
            expected.append(["APPLIED", "1"])
        expected.extend([["FLAGS", str(phase), *map(str, grapple_live.NATIVE_FLAGS)],
                         ["CELLS", str(phase), *map(str, words)]])
    require(list(rows(folder/"entry-update.log")) == expected,
            "Expected only World 1095 to change before actor logic")
    require(tuple(map(int, frames[1]["FLAGS"])) == grapple_live.NATIVE_FLAGS
            and tuple(map(int, frames[1]["CELLS"])) == grapple_live.CONTROL_WORDS
            and result["world_keys"][1095] == [(1, True)]
            and all(int(f["CELLS"][34]) == grapple_live.CONTROL_WORDS[34] for f in frames.values()),
            "Synthetic grapple missing or changed")
    events = result["checkpoint_events"] = (folder/"checkpoint.log").read_text().splitlines()
    require(events == [f"ENTRY {route.MAP} PLAYER",
                       f"CAPTURE {(folder/'checkpoint.txt').read_text().strip()} OVERLAP"]
            and not any((folder/name).exists() for name in (
                "restore.txt", "restore-previous.txt", "collectibles.entry", "campaign.json",
                "transition.txt", "wipe.txt", "campaign-rules-error.txt")), "Mixed or restored control")


def inspect_control(folder):
    # Direct route.inspect rightly refuses *any* entry. Replay the same native
    # and four-socket checks on the original files, with a separate entry gate.
    result = dict(scope=SCOPE, synthetic_grapple_bit=1095, passed=False, diagnostic_passed=False,
                  slide=False, errors=[])
    try:
        plan = json.loads((folder/"route.json").read_bytes())
        require(plan["diagnostic"] == CONTROL and plan["mode"] == "synthetic"
                and plan["synthetic_grapple_bit"] == 1095 and (folder/MARK).read_text() == SCOPE+"\n"
                and plan["level"] == route.MAP and plan["players"] == 4 and plan["axis"] == route.AXIS
                and plan["watch"] == route.WATCH and plan["sna"] == route.SHA
                and type(plan["ticks"]) is int and 180 <= plan["ticks"] <= 7200
                and re.fullmatch("[0-9a-f]{64}", plan["host"]), "Invalid synthetic grapple manifest")
        result.update(host=plan["host"], retail_actors=plan.get("retail_actors"))
        frames = route.host_frames(folder)
        points = route.describe(frames, result)
        actors = route.snapshots(frames, result)
        trace, = folder.glob("*.trace")
        require(len(frames) == plan["ticks"] and not result["truncated"], "Short or partial control")
        clock = route.native(trace, frames, points, result)
        verify_control(folder, frames, result)
        owners = frames[1]["OWNERS"]
        require(len(set(map(int, owners))) == 4 and min(map(int, owners)) > 0
                and len(result["owners"]) == 1, "Missing or changed control owners")
        key = result["world_keys"][1158]
        require(key[0] == (1, False) and (len(key) == 1 or len(key) == 2 and key[1][1] is True),
                "World 1158 missing, pre-cleared or reset")
        require(all(f["STATE"][3] == "1" and f["EXTRA"][0] == "12" and f["LIFE"] == ["0"]*5
                    and min(hp(f)[:4]) > 0 for f in frames.values()), "Missing or dead hero")
        polls = route.mailboxes(folder, len(frames))
        commits = route.relay_samples(folder, owners)
        for seat in SEATS:
            result["players"][seat]["pilot"] = route.peer_check(folder, seat, frames, polls, commits, Pilot)
        result["peer_agreement"] = True
        water = route.movement(trace, frames, points, result)
        route.intro(frames, points, actors, water, result, continuing=True)
        route.slide(frames, points, result)
        route.checkpoint(folder, frames, actors, water, result)
        finish(trace, clock, frames, points, actors, water, result, synthetic=True)
        result["diagnostic_passed"] = "defeat" in result
    except (ValueError, KeyError, TypeError, IndexError, OSError, RuntimeError, struct.error) as exc:
        result["errors"].append(str(exc))
    return result


def inspect(folder, *, synthetic_grapple=False):
    folder = Path(folder)
    if synthetic_grapple:
        return inspect_control(folder)
    scope = "direct Water_20 falling ice; local encounter only"
    try:
        plan = json.loads((folder/"route.json").read_bytes())
        require(isinstance(plan, dict) and not any("synthetic" in k.lower() for k in plan)
                and not (folder/MARK).exists() and not folder.name.startswith(f"diagnostic-{CONTROL}-")
                and not (folder/"entry-update.log").exists(), "Synthetic or staged capture in strict audit")
    except (OSError, ValueError) as exc:
        return dict(scope=scope, passed=False, errors=[str(exc)])
    result = route.inspect(folder, pilot_type=Pilot, finish=finish)
    result["scope"] = scope
    result["passed"] = result["passed"] and "defeat" in result
    return result


def audit(folder):
    result = inspect(folder)
    require(result["passed"], "; ".join(result["errors"]))
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--record", action="store_true")
    mode.add_argument("--capture", "--audit", type=Path)
    cli.add_argument("--ticks", type=int)
    cli.add_argument("--synthetic-grapple", action="store_true",
                     help="Record or replay the isolated 1095-only control; no strict or campaign credit")
    args = cli.parse_args()
    if args.capture and args.ticks is not None:
        cli.error("--ticks is for --record only")
    folder = args.capture or record(TICKS if args.ticks is None else args.ticks,
                                    synthetic_grapple=args.synthetic_grapple)
    report = inspect(folder, synthetic_grapple=args.synthetic_grapple)
    text = json.dumps(report, indent=2, allow_nan=False)
    if args.record:
        (folder/"result.json").write_text(text+"\n")
    print(text)
    if not report["diagnostic_passed" if args.synthetic_grapple else "passed"]:
        raise SystemExit(1)
