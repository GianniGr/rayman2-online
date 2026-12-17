"""Offline only. Disposable wire/native/save fixtures, never a playable recording."""
from collections import defaultdict
import asyncio
import contextlib
import io
import json
from pathlib import Path
import shutil
import struct
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, Mock, patch

from net.campaign import Campaign
from net.checkpoints import checksum
from net.progress import Progress
from net.test_progress import world_padding, world_snapshot
from qa import boat_interrupt as q


PIN, CUT, ABSENT, JOIN, AGAIN, END = 480, 482, 483, 489, 520, 546
OLD, EMPTY, NEW = (1, 2, 3, 4), (1, 0, 3, 4), (1, 5, 3, 4)
FLAGS, CELLS = "0 0 0 0 0 0 0", " ".join(map(str, world_padding()))
ARCHIVE = q.boat.ROOT/"buildlogs/evidence/diagnostic-boat-28k1jhjf"
PACE = q.boat.ROOT/"buildlogs/evidence/diagnostic-boat-qx1nhdx2"
INTERRUPT = q.boat.ROOT/"buildlogs/evidence/diagnostic-boat-interrupt-7bfab194"


def text(values):
    return " ".join(map(str, values))


def save(folder, owners, silent, replacement_hp):
    path = folder/"campaign.json"
    initial, final = folder/"initial", folder/"final"
    initial.mkdir()
    final.mkdir()
    game = Campaign(path, ["Boat01", "Boat02"], "Boat01", dedicated=True)
    for f in folder.glob("campaign.json*"):
        shutil.copyfile(f, initial/f.name)
    if silent:
        (final/"maps.txt").write_text("1 Boat01\n")
        return
    header = world_snapshot("Boat02", END, player=True)
    block = struct.pack("<4sBB2xQ4B", b"OHP1", 15, 15, 123, 12, 30, 110, 12)
    block += b"".join(struct.pack("<I4B", owner, h, 30, 110, 12)
                      for owner, h in zip(owners, (12, replacement_hp, 12, 12)))+bytes(4)
    body = b"OSP3"+header[4:-4]+block
    raw = body+struct.pack("<I", checksum(body))
    game.advance("Boat02", (0, 0, 0), prepare=Progress.prepare_transfer(raw))
    (folder/"checkpoint-state.exit").write_bytes(raw)
    (folder/"transition.txt").write_text(f"{END} boat02\n")
    (folder/"transition-entry.txt").write_text(f"{END} 0 0 0\n")
    (folder/"exit-proof.txt").write_text(f"{END} Boat01 boat02 0\n")
    (final/"checkpoint-state.entry").write_bytes(raw)
    (final/"checkpoint.log").write_text("ENTRY Boat02 PLAYER\n")
    (final/"maps.txt").write_text(f"1 Boat01\n{END+1} Boat02\n")
    (final/"entry-update.log").write_text(f"ENTRY Boat02\nFLAGS 1 {FLAGS}\nCELLS 1 {CELLS}\n"
                                         f"APPLIED 1\nFLAGS 2 {FLAGS}\nCELLS 2 {CELLS}\n")


def history(recover=False, pressure=False, overlap=False):
    ops, edges = [], []

    def call(t, name, value=-1, rule=1):
        ops.append(f"Boat01 {t} 23 {rule} {name} {value}")

    def edge(t, a, b):
        edges.append(f"EDGE {t} Boat01 23 15 17 0 {a} {b}")

    def wake(t):
        for n in range(t-19, t+1):
            call(n, "eMetaAction_FrozenWait")
        call(t, "eProc_SetBrainComputeFrequency")
        call(t, "eProc_ChangeMyComport")
        edge(t, 1, 3)

    def interval(start, pin, last, owner):
        for t in range(start, pin+1, 4):
            call(t, "eFunc_DistanceToPerso")
            call(t, "eCond_Lesser", int(t == pin))
        call(pin, "eProc_SetBrainComputeFrequency")
        call(pin, "eProc_TransparentDisplay")
        call(pin, "eCond_IsCustomBitSet", 0)
        call(pin, "eProc_ChangeMyComport")
        edge(pin, 3, 2)
        call(pin, "ECO_OWNER_SEAT", owner)
        for t in range(pin, last+1):
            call(t, "eFunc_DistanceToPerso")
            call(t, "eProc_SetTransparency")
            if t % 4 == 2:
                call(t, "eCond_Lesser", int(t == END))
            if t % 8 == 2 and t != END:
                call(t, "eCond_Greater", 0, 2)

    wake(440)
    interval(440, PIN, CUT, 2)
    if recover:
        wake(504)
    else:
        edge(ABSENT+overlap, 2, 3)
    interval(504 if recover else 484, 484 if pressure else AGAIN, END, 1)
    call(END, "eProc_ChangeMyComport")
    edge(END, 2, 4)
    call(END, "eProc_SetHitPointsInit")
    call(END, "eFunc_GetHitPoints")
    call(END, "eCond_Equal", 1)
    call(END, "eProc_ChangeMap")
    call(END, "ECO_EXIT_SEAT", 1)
    return ops, ["VISIT 1 Boat01", *edges, f"BOUNDARY {END} EXIT boat02 0"]


def point(t, seat, pressure=False, overlap=False):
    if t > END:
        return q.boat.SPAWN["Boat02"]
    if seat == 2 and t >= ABSENT+overlap:
        # Vacancy mirrors P1. A neutral fresh clone trails on the slide.
        if t >= JOIN:
            x, y, z = point(t, 1, pressure)
            return x, y-min(12, .5*(t-JOIN+1)), z
        seat = 1
    distance = {1: 48.7 if pressure else 87, 2: 47, 3: 155, 4: 160}[seat]
    x, y, z = q.GATE
    if t >= 479:
        return x, y-distance+(t-479)*(.38 if seat == 1 and pressure else 1), z
    return tuple(a+max(0, t-30)*(b-a)/449 for a, b in zip(q.boat.SPAWN["Boat01"], (x, y-distance, z)))


def fixture(folder, owners=NEW, *, pressure=False, silent=False, overlap=False, saved_hp=30,
            released=False):
    save(folder, owners, silent, saved_hp)
    plan = q.manifest("f"*64)
    (folder/"route.json").write_text(json.dumps(plan))
    (folder/q.boat.MARKER).write_text(q.MARKER)
    logs = defaultdict(list)
    ops, trace = history(pressure=pressure, overlap=overlap)
    visits = [("a", 1, END, "Boat01")]
    if silent:
        ops = [op for op in ops if int(op.split()[1]) <= CUT]
        trace = trace[:3]
        logs["final/game.log"] = ["# level Boat01"]+[
            f"{t+59} hash mode=9 lvl=Boat01" for t in range(END+1)]
    else:
        visits.append(("b", END+1, END+90, "Boat02"))
        logs["b.trace"] = ["VISIT 1 Boat02"]
        (folder/"b.trace.ai").touch()
        logs["game.log"] = ["# level Boat01"]+[
            f"{t+59} hash mode={6 if t == END else 9} lvl=Boat01" for t in range(END+1)]
    logs["a.trace.ai"], logs["a.trace"] = ops, trace
    for prefix, first, last, level in visits:
        logs[prefix+".interaction.log"] = [f"LEVEL {t} {t-first+1} {level}" for t in range(first, last+1)]
        logs[prefix+".life.log"] = [f"LIFE {t} 0 0 0 0 0" for t in range(60, last-first+2, 60)]
    pilots, sockets, buttons, seq = {}, {}, {}, defaultdict(int)
    relay, polls = logs["relay.input.log"], logs["native.input.log"]

    def send(g, t, key, src):
        seat = 2 if g == 5 else g
        seq[g] += 1
        buttons[g] = key
        sockets[g].append(f"INPUTT {seq[g]} {key} {src}"+(" 16385" if src else ""))
        row = f"{10*t+5} {seat} {g} {seq[g]} {key} {t}"
        relay.extend([f"RECV {row} {src} "+("OK" if src else "STALE"),
                      f"COMMIT {row} "+(f"{g} OK" if src else "0 STALE")])

    for t in range(1, visits[-1][2]+1):
        roster = OLD if t < ABSENT else EMPTY if t < JOIN else NEW
        # A step can have read controls before the relay closed that seat.
        ids = OLD if overlap and t == ABSENT else roster
        mask = 15 if roster[1] else 13
        for s, g in enumerate(roster, 1):
            if not g:
                continue
            if g not in sockets:
                pilots[g] = q.Pilot(plan, s, g == 5)
                log = sockets[g] = logs["fresh-p2.log" if g == 5 else f"p{s}.log"]
                log.append(f"ID {s}")
                send(g, t-1, 0, 0)
                log.extend(["TIMED 1", "ROSTER 15", "GENERATIONS "+text(ids), "HEADING 1", "LEVEL 1 Boat01"])
            elif t in (ABSENT, JOIN):
                sockets[g].extend(["GENERATIONS "+text(roster), f"ROSTER {mask}"])
            if t == END+1:
                sockets[g].append(f"LEVEL {t} Boat02 0 0 0")
        samples, keys = [], []
        for s, g in enumerate(ids, 1):
            release = released and s == 2 and t == ABSENT
            live = g and seq[g] > 1 and not END < t <= END+3 and not release
            key = buttons[g] if live else 0
            keys.append(key)
            samples.extend([g, seq[g]] if live else [0, 0])
            if not g:
                continue
            if release:
                polls.append(f"POLL {10*t} 2 0 0 0 0 RELEASE 0")
            elif live:
                stamp = 10*t-int(overlap and t == ABSENT)
                if released and t == ABSENT:
                    stamp = 10*t - (2 if s == 1 else 0)
                polls.append(f"POLL {stamp} {s} {seq[g]} {g} {key} 0 OK 0")
            elif t < END:
                polls.append(f"POLL {10*t} {s} {seq[g]} 0 0 0 OK 0")
            if t <= END and s != 1:
                logs["a.movement.log"].append(
                    f"MOVE1 {t} {s} {g+10} Boat01 {key} 29439 {key} 767 1 0 {text(point(t-1,s,pressure,overlap))}")
            if key:
                logs["a.heading.log"].append(
                    f"HEADING1 {t} {s} {g+10} Boat01 {key} {g} {seq[g]} 16385 0 1")
        polls.append(f"FRAME {10*t+1} {t}")
        a, b, c, d = (text(point(t, s, pressure, overlap)) for s in q.SEATS)
        second = {2: 12, 0: -1, 5: 30}[ids[1]]
        fields = dict(CREDIT="0 0 -1", FLAGS=FLAGS, CELLS=CELLS, MAXHP=f"30 {30 if ids[1] else 0}",
                      SCENE="0", EGATE="0", EXTRA=f"12 {c} 12 30 {d} 12 30", KEYS=text(keys+[0]*8),
                      STATE=f"{a} 1 {b}", WORLD=f"12 {second} 0 0")
        frame = {k: v.split() for k, v in fields.items()}
        frame["LIFE"] = ["0"]*5
        logs["host.world.log"].extend([f"OWNERS {t} {text(ids)}", f"SAMPLES {t} {text(samples)}",
                                       f"LIFE {t} 0 0 0 0 0", *(f"{k} {t} {v}" for k, v in fields.items())])
        for s, g in enumerate(roster, 1):
            if not g:
                continue
            log = sockets[g]
            log.append(f"LIFE {t} 0 0")
            for k, v in fields.items():
                if k == "STATE":
                    log.extend([f"ACTIVE {t} {mask}", f"SAMPLE {t} {samples[2*s-1]}"])
                log.append(f"{k} {t} {v}")
            if s == 1 and t in (1, ABSENT, JOIN, END+1):
                log.append(f"DRIVERS {t} {mask} {text(roster)} {text(roster)}")
            if s == 2 and t == CUT:
                log.append(f"CLOSE {t} {PIN} {t} {10*t+2}")
                relay.append(f"COMMIT {10*t+(9 if released else 10 if overlap else 3)} 2 2 0 0 {t} 0 CLOSED")
            elif t % 3 == 0:
                send(g, t, pilots[g].command(t, frame) if t <= END else 0, t)
    for name, lines in logs.items():
        (folder/name).write_text("\n".join(lines)+"\n", encoding="ascii")


class Interrupt(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        scratch = tempfile.TemporaryDirectory()
        cls.addClassCleanup(scratch.cleanup)
        cls.folder = Path(scratch.name)
        fixture(cls.folder)

    def reject(self, name, old, new, error, folder=None):
        root = folder or self.folder
        path = root/name
        before = path.read_bytes()
        try:
            data = path.read_text()
            self.assertIn(old, data)
            path.write_text(data.replace(old, new, 1))
            result = q.inspect(root)
            self.assertFalse(result["passed"])
            self.assertIn(error, result["errors"][0])
        finally:
            path.write_bytes(before)

    def test_new_approach_is_limited_to_departing_p2(self):
        plan = q.manifest("a"*64, lead_hops=True)
        self.assertEqual(q.Pilot(plan, 2).route.delay, "uphill")
        self.assertTrue(q.Pilot(plan, 2).route.split)
        for seat in (1, 3, 4):
            self.assertFalse(q.Pilot(plan, seat).route.split)
        replacement = q.Pilot(plan, 2, fresh=True)
        self.assertFalse(replacement.route.split)
        self.assertEqual(replacement.command(2000, {}), 0)
        self.assertFalse(q.Pilot(q.manifest("a"*64), 2).route.split)

    def test_trim_vacancy_and_fresh_guest(self):
        plan = q.manifest("a"*64, trim=True)
        self.assertNotIn("lead_hops", plan)
        self.assertIsNone(q.Pilot(plan, 2).route.delay)
        self.assertEqual(q.Pilot(plan, 2, fresh=True).command(2000, {}), 0)
        pilot = q.Pilot(plan, 1)
        with patch.object(pilot.route, "command", return_value=0):
            pilot.command(2000, {"WORLD": ["12", "-1"]})
        self.assertTrue(pilot.route.trim and pilot.route.lead and not pilot.route.pace)
        with self.assertRaisesRegex(ValueError, "Conflicting"):
            q.manifest("a"*64, trim=True, lead_hops=True)
        for flag in ("lead_hops", "trim"):
            with self.assertRaisesRegex(ValueError, "Conflicting"):
                q.manifest("a"*64, arc=True, **{flag: True})
        plan = q.manifest("a"*64, arc=True)
        self.assertEqual(plan["launch"], "arc")
        for flag in ("lead_hops", "trim", "arc"):
            with self.assertRaisesRegex(ValueError, "Conflicting"):
                q.manifest("a"*64, order=True, **{flag: True})
        self.assertEqual(q.manifest("a"*64, order=True)["launch"], "order")
        self.assertEqual(q.Pilot(plan, 2, fresh=True).command(2000, {}), 0)

    def test_complete_native_reset_replacement_and_committed_arrival(self):
        out = io.StringIO()
        with patch.object(q, "record", side_effect=AssertionError), contextlib.redirect_stdout(out):
            code = q.main(["--audit", str(self.folder)])
        r = json.loads(out.getvalue())
        self.assertEqual(code, 0, r)
        self.assertEqual((r["pin"], r["pair"], r["absent"], r["replacement"]), (480, 482, 483, 489))
        self.assertEqual((r["reset_proof"], r["repin"], r["owner"], r["exit"]), ("I2->I3", 520, 1, 546))
        self.assertEqual((r["leases"]["2"], r["leases"]["5"]), (12, 15))
        self.assertEqual((r["health"][1], r["save"]["revision"], r["arrival"]), ([5, 30, 30, 110, 12], 2, 547))

    def test_explicit_recovery_requires_new_wait_and_native_entry(self):
        ops, trace = history(True)
        files = [self.folder/name for name in ("a.trace.ai", "a.trace")]
        before = [p.read_bytes() for p in files]
        try:
            for path, lines in zip(files, (ops, trace)):
                path.write_text("\n".join(lines)+"\n")
            r = q.inspect(self.folder)
            self.assertTrue(r["passed"], r)
            self.assertEqual(r["reset_proof"], "native I1 reinitialization")
            self.reject("a.trace.ai", "Boat01 485 ", "Boat01 484 23 1 MORB_FADE_REARM 2\nBoat01 485 ",
                        "No native reset")
            self.reject("a.trace.ai", "Boat01 495 23 1 eMetaAction_FrozenWait -1\n", "", "FrozenWait")
            self.reject("a.trace", "EDGE 504 Boat01 23 15 17 0 1 3\n", "", "native edges")
        finally:
            for path, data in zip(files, before):
                path.write_bytes(data)

    def test_silence_or_retreat_and_old_dispatch_never_rearm(self):
        self.reject("a.trace", "EDGE 483 Boat01 23 15 17 0 2 3\n", "", "No native reset")
        self.reject("a.trace", "EDGE 483 ", "EDGE 481 ", "Reset outside vacancy")
        for node in ("ECO_RETREAT_SEAT 2", "eProc_SetHitPointsInit -1", "eProc_ChangeMap -1",
                     "ECO_EXIT_SEAT 2", "eProc_SetTransparency -1"):
            self.reject("a.trace.ai", "Boat01 484 ", f"Boat01 483 23 1 {node}\nBoat01 484 ", "Stale operation")

    def test_silent_controller_without_transfer_is_a_failure(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            fixture(root, silent=True)
            result = q.inspect(root)
            self.assertFalse(result["passed"])
            self.assertEqual(result["stage"], "interrupted", result)
            self.assertIn("No native reset", result["errors"][0])
            self.assertEqual(result["no_transfer"]["revision"], 1)
            self.reject("fresh-p2.log", "WORLD 546 12 30", "WORLD 546 12 12", "divergent WORLD", root)
            self.reject("final/game.log", "605 hash mode=9", "605 hash mode=6", "engine change", root)
            self.reject("a.trace.ai", "Boat01 481 23 1 eProc_SetTransparency -1\n", "", "Expected #23", root)
            self.reject("p1.log", "DRIVERS 483 13 1 0", "DRIVERS 483 13 1 2", "atomic driver", root)

    def test_expired_is_timed_from_last_receive_and_must_match_native_release(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            fixture(root)
            # Insert a 400 ms wall-clock stall after WORLD 1. P3 releases
            # at 350 ms, then resumes on the same connection at source 3.
            for name in ("relay.input.log", "native.input.log", "p2.log"):
                path = root/name
                lines = []
                for row in q.rows(path):
                    if row[0] == "CLOSE":
                        row[-1] = str(int(row[-1])+400_000_000)
                    if row[0] in ("RECV", "COMMIT", "FRAME", "POLL") and int(row[1]) > 11:
                        row[1] = str(int(row[1])+400_000_000)
                    if row[0] == "POLL" and row[1] in ("400000020", "400000030") and row[2] == "3":
                        row[3:] = "0 0 0 0 RELEASE 0".split()
                    lines.append(text(row))
                if name == "relay.input.log":
                    lines.insert(8, "COMMIT 350000005 3 3 0 0 1 0 EXPIRED")
                path.write_text("\n".join(lines)+"\n")
            r = q.inspect(root)
            self.assertTrue(r["passed"], r)
            self.assertEqual(r["clock"]["expired"], [(1, 3, 3, 350000000)])
            self.assertEqual(r["clock"]["release_polls"], 2)
            self.reject("native.input.log", "POLL 400000020 3 0 0 0 0 RELEASE 0\n", "", "idle poll", root)
            for bad in ("350000004 3 3 0 0 1 0", "350000005 3 3 0 1 1 0", "350000005 3 3 0 0 1 3"):
                self.reject("relay.input.log", "350000005 3 3 0 0 1 0", bad, "timeout release", root)
            self.reject("relay.input.log", "COMMIT 350000005 3 3 0 0 1 0 EXPIRED\n", "",
                        "disagrees with relay", root)
            self.reject("relay.input.log", "0 EXPIRED\n", "0 EXPIRED\nCOMMIT 350000006 3 3 0 0 1 0 EXPIRED\n",
                        "timeout release", root)
            self.reject("relay.input.log", "350000005 3 3 0 0 1", "350000005 3 3 0 0 2", "reversed relay", root)

    def test_closed_between_keyboard_and_neutral_guest_poll(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            fixture(root, overlap=True, released=True)
            r = q.inspect(root)
            self.assertTrue(r["passed"], r)
            self.assertTrue(r["clock"]["released_neutral"])
            self.assertNotIn("old_sample", r["clock"])
            self.assertEqual(r["last_p2_radial"], 482)
            self.reject("relay.input.log", "4829 2 2 0 0", "4828 2 2 0 0", "release overlap", root)
            self.reject("a.trace.ai", "Boat01 484 ", "Boat01 483 23 1 ECO_EXIT_SEAT 2\nBoat01 484 ",
                        "release overlap", root)

    def test_one_in_flight_step_requires_poll_closed_frame_order_and_lost_authority(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            fixture(root, overlap=True)
            r = q.inspect(root)
            self.assertTrue(r["passed"], r)
            self.assertEqual((r["last_p2_radial"], r["clock"]["overlap"], r["absent"]), (482, 483, 484))
            self.assertEqual(r["radial_steps"], [3, 27])
            self.reject("relay.input.log", "4830 2 2 0 0", "4831 2 2 0 0", "authority overlap", root)
            self.reject("relay.input.log", "4830 2 2 0 0", "4828 2 2 0 0", "disagrees with relay", root)
            self.reject("a.trace.ai", "Boat01 484 ", "Boat01 483 23 1 ECO_EXIT_SEAT 2\nBoat01 484 ",
                        "authority overlap", root)
            self.reject("p3.log", "ACTIVE 483 13", "ACTIVE 483 15", "Disagreement", root)
            self.reject("a.trace.ai", "Boat01 482 23 2 eCond_Greater 0\n", "", "Expected #23", root)
            self.reject("a.trace", "EDGE 484 ", "EDGE 483 ", "Reset outside vacancy", root)

    def test_replacement_hp_is_bound_to_fresh_body_and_transfer(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            fixture(root, saved_hp=12)
            self.assertIn("OHP1", q.inspect(root)["errors"][0])
        frames = q.boat.host_frames(self.folder)
        loss = q.turnover(self.folder, frames)
        for t, wrong in ((482, "30"), (483, "12"), (489, "12"), (546, "29"), (547, "12")):
            with self.subTest(t=t), patch.dict(frames[t], WORLD=["12", wrong, "0", "0"]):
                with self.assertRaisesRegex(ValueError, "Interrupted party"):
                    q.party(frames, loss, END, AGAIN)

    @unittest.skipUnless((INTERRUPT/"route.json").exists(), "Interrupted recording unavailable")
    def test_real_interrupt_checks_all_five_lifetimes_then_fails_native_rearm(self):
        out = io.StringIO()
        with patch.object(q, "record", side_effect=AssertionError), contextlib.redirect_stdout(out):
            self.assertEqual(q.main(["--audit", str(INTERRUPT)]), 1)
        r = json.loads(out.getvalue())
        self.assertFalse(r["passed"])
        self.assertEqual(r["stage"], "interrupted", r)
        self.assertIn("No native reset", r["errors"][0])
        self.assertEqual((r["pin"], r["pair"], r["absent"], r["replacement"]), (2078, 2081, 2083, 2089))
        clock = r["clock"]
        self.assertEqual((len(clock["expired"]), clock["release_polls"]), (16, 23))
        self.assertEqual((clock["closed_world"], clock["overlap"], clock["old_sample"]), (2081, 2082, [2, 714]))
        self.assertEqual(r["peers"]["fresh-p2"]["samples"], 906)
        self.assertEqual((r["leases"]["2"], r["leases"]["5"]), (2, 5))
        self.assertEqual((r["no_transfer"]["p1"]["first_inner"], r["no_transfer"]["fresh_p2"]["first_inner"]),
                         (2152, 2154))
        self.assertEqual(r["silent_worlds"], 919)
        self.assertNotIn("repin", r)
        self.assertNotIn("save", r)

    def test_p1_pressure_requires_actual_reset_then_another_pair_under_fresh_roster(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            fixture(root, pressure=True)
            r = q.inspect(root)
            self.assertTrue(r["passed"], r)
            self.assertEqual((r["reset"], r["repin"], r["replacement_pair"]), (483, 484, 498))
            self.assertLess(r["close_radii_p1_p2"][0], 48)
            path = root/"a.trace"
            path.write_text(path.read_text().replace("EDGE 483 Boat01 23 15 17 0 2 3\n", ""))
            self.assertIn("No native reset", q.inspect(root)["errors"][0])

    def test_both_fades_and_single_rearmed_dispatch_are_mandatory(self):
        self.reject("a.trace.ai", "ECO_OWNER_SEAT 2", "ECO_OWNER_SEAT 3", "Expected #23")
        for row in ("482 23 2 eCond_Greater 0", "481 23 1 eProc_SetTransparency -1",
                    "516 23 1 eCond_Lesser 0", "526 23 1 eCond_Lesser 0",
                    "546 23 1 eFunc_GetHitPoints -1", "546 23 1 eCond_Equal 1"):
            self.reject("a.trace.ai", f"Boat01 {row}\n", "", "Expected #23")
        for op in ("ECO_OWNER_SEAT", "ECO_EXIT_SEAT"):
            self.reject("a.trace.ai", op+" 1", op+" 2", "Expected #23")
        self.reject("a.trace.ai", "ECO_EXIT_SEAT 1\n", "ECO_EXIT_SEAT 1\nBoat01 546 23 1 ECO_EXIT_SEAT 1\n",
                    "Extra dispatch")
        self.reject("a.trace", "EXIT boat02", "EXIT other", "natural EXIT")

    def test_bad_pre_step_geometry_cannot_be_excused_by_receipts(self):
        frames = q.boat.host_frames(self.folder)
        loss = q.turnover(self.folder, frames)
        ops = [q.operation(row) for row in q.rows(self.folder/"a.trace.ai")]
        edges = [(int(r[1]), *map(int, r[3:])) for r in q.rows(self.folder/"a.trace") if r[0] == "EDGE"]
        for t, seat, distance, reason in ((479, 1, 47.5, "P2 fade geometry"),
                                           (482, 2, 24, "P2 fade geometry"),
                                           (519, 2, 45, "native winner"),
                                           (545, 1, 26, "inner check")):
            with self.subTest(t=t):
                row = frames[t]["STATE"]
                i = (seat-1)*4
                x, y, z = q.GATE
                changed = row[:i]+list(map(str, (x, y-distance, z)))+row[i+3:]
                with patch.dict(frames[t], STATE=changed), self.assertRaisesRegex(ValueError, reason):
                    q.controller(ops, edges, frames, loss, END, {})

    def test_loss_must_be_a_real_close_and_new_lease(self):
        self.reject("p2.log", "CLOSE 482", "CLOSE 480", "Unpaired close")
        self.reject("p2.log", "CLOSE 482 480 482 4822", "CLOSE 482 480 482 4800", "native interval")
        self.reject("relay.input.log", "0 CLOSED", "0 EXPIRED", "Invalid P2 timeout")
        self.reject("relay.input.log", "RECV 4885 2 5", "RECV 4885 2 2", "Reused")
        self.reject("a.movement.log", "MOVE1 489 2 15", "MOVE1 489 2 12", "Actor changed")
        self.reject("p1.log", "DRIVERS 483 13 1 0", "DRIVERS 483 13 1 2", "atomic driver")
        self.reject("p3.log", "GENERATIONS 1 5", "GENERATIONS 1 2", "GENERATIONS")
        self.reject("fresh-p2.log", "INPUTT 2 0 489", "INPUTT 2 2 489", "wrong timed command")
        self.reject("p2.log", "SAMPLE 482 161", "SAMPLE 482 0", "divergent SAMPLE")
        self.reject("host.world.log", "OWNERS 489 1 5", "OWNERS 489 1 2", "exactly one vacancy")
        self.reject("native.input.log", "POLL 4920 2 2 5", "POLL 4920 2 2 2", "disagrees with relay")
        self.reject("host.world.log", "SAMPLES 492 1 164 5 2", "SAMPLES 492 1 164 2 2", "unbound sample")
        self.reject("p4.log", "ACTIVE 483 13", "ACTIVE 483 15", "active mask")

    def test_late_join_race_allows_only_a_matched_empty_legacy_pair(self):
        path = self.folder/"fresh-p2.log"
        original = path.read_bytes()
        try:
            f = q.boat.host_frames(self.folder)[488]
            state = text([*f["STATE"][:3], "0", *f["STATE"][4:]])
            prelude = f"LEVEL 1 Boat01\nSTATE 488 {state}\nWORLD 488 12 -1 0 0\n"
            body = path.read_text().replace("LEVEL 1 Boat01\n", "")
            path.write_text(body.replace("TIMED 1\n", prelude+"TIMED 1\n"))
            r = q.inspect(self.folder)
            self.assertTrue(r["passed"], r)
            self.reject("fresh-p2.log", "WORLD 488 12 -1", "WORLD 488 12 12", "vacancy prelude")
        finally:
            path.write_bytes(original)

    def test_incomplete_arrival_cannot_be_hidden_by_summary(self):
        (self.folder/"diagnostic.json").write_text('{"passed":true}')
        self.reject("fresh-p2.log", "WORLD 636 12 30", "WORLD 636 12 7", "divergent WORLD")
        self.reject("b.life.log", "LIFE 60 0", "LIFE 60 2", "Interrupted Boat02 life")
        self.reject("a.life.log", "LIFE 480 0 0 0 0 0\n", "", "native LIFE timeline")
        self.reject("final/maps.txt", "547 Boat02", "546 Boat02", "native map timeline")
        self.reject("final/checkpoint.log", "PLAYER", "REVISIT", "native PLAYER")
        with tempfile.TemporaryDirectory() as work:
            fixture(Path(work), OLD)
            self.assertIn("OHP1", q.inspect(work)["errors"][0])

    def test_watch_ignores_partial_pair_and_rejects_late_close(self):
        ops, _ = history()
        with tempfile.TemporaryDirectory() as work:
            path = Path(work)/"test.ai"
            prefix = "\n".join(op for op in ops if int(op.split()[1]) <= CUT)
            path.write_bytes(prefix.encode())
            watch = q.Watch()
            self.assertIsNone(watch.poll(path, CUT))
            with path.open("ab") as out:
                out.write(b"\n")
            self.assertIsNone(watch.poll(path, CUT-1))
            self.assertEqual(watch.poll(path, CUT), (PIN, CUT))
            with path.open("ab") as out:
                out.write(b"Boat01 483 23 1 eProc_SetHitPointsInit -1\n")
            with self.assertRaisesRegex(ValueError, "window"):
                watch.poll(path, CUT)
            path.write_text(prefix.replace("ECO_OWNER_SEAT 2", "ECO_OWNER_SEAT 1")+"\n")
            with self.assertRaisesRegex(ValueError, "P2 pin"):
                q.Watch().poll(path, CUT)

    def test_recorder_closes_before_next_send_and_replacement_only_sends_neutral(self):
        async def replay(root, fresh):
            name = "fresh-p2.log" if fresh else "p2.log"
            raw = (self.folder/name).read_bytes().splitlines(True)
            incoming = iter(r for r in raw if not r.startswith((b"ID ", b"INPUTT ", b"CLOSE ")))
            writer = SimpleNamespace(write=Mock(), drain=AsyncMock())
            peer = SimpleNamespace(slot=2, seq=0, writer=writer, close=AsyncMock())
            ai = root/"a.trace.ai"
            ops, trace = history()
            ai.with_suffix("").write_text("\n".join(trace[:3])+"\n")

            async def line():
                r = next(incoming, b"")
                if r.startswith(b"WORLD 482 "):
                    ai.write_text("".join(op+"\n" for op in ops if int(op.split()[1]) <= CUT))
                return r

            peer._line = line
            with patch.object(q, "audit_ns", return_value=4822):
                result = await q.stream(peer, root, root, q.manifest("f"*64), asyncio.Event(), fresh=fresh)
            self.assertEqual(result, not fresh)
            self.assertEqual(peer.close.await_count, int(not fresh))
            self.assertEqual((root/name).read_bytes().splitlines(), [r.strip() for r in raw])
            self.assertEqual([args[0][0] for args in writer.write.call_args_list],
                             [q.boat.SUBSCRIBE]+[r.strip()+b"\n" for r in raw if r.startswith(b"INPUTT ")])

        with tempfile.TemporaryDirectory() as work:
            asyncio.run(replay(Path(work), False))
            asyncio.run(replay(Path(work), True))

    @unittest.skipUnless((ARCHIVE/"route.json").exists(), "Inset recording unavailable")
    def test_real_native_pair_and_p2_approach_are_not_interruption_proof(self):
        trace = sorted(ARCHIVE.glob("*.trace.ai"))[0]
        with tempfile.TemporaryDirectory() as work:
            path = Path(work)/"prefix.ai"
            path.write_bytes(b"".join(r for r in trace.read_bytes().splitlines(True) if int(r.split()[1]) <= 2078))
            watch = q.Watch()
            self.assertIsNone(watch.poll(path, 2077))
            self.assertEqual(watch.poll(path, 2078), (2076, 2078))
        f = q.boat.host_frames(ARCHIVE)
        _, leases, _, axes = q.actor_logs(sorted(ARCHIVE.glob("*.trace"))[0], f, 2110)
        self.assertEqual(len(leases), 4)
        self.assertTrue(all((t, 2) in axes for t in range(2076, 2079)))
        pilot = q.Pilot(q.manifest("a"*64), 2)
        sent = {int(r[3]): int(r[2]) for r in q.rows(ARCHIVE/"p2.log")
                if r[0] == "INPUTT" and 0 < int(r[3]) <= 2078}
        self.assertEqual({t: pilot.command(t, f[t]) for t in range(3, 2079, 3)}, sent)
        self.assertFalse(q.inspect(ARCHIVE)["passed"])

    @unittest.skipUnless((PACE/"route.json").exists(), "Pace recording unavailable")
    def test_pace_prefix_would_close_in_real_paired_interval(self):
        # Replay the actual socket and flushed native prefix, not generated positions.
        trace = sorted(PACE.glob("*.trace"))[0]
        raw = (PACE/"p2.log").read_bytes().splitlines(True)
        cut = next(i for i, line in enumerate(raw) if line.startswith(b"WORLD 2096 "))
        incoming = iter(r for r in raw[:cut+1] if not r.startswith((b"ID ", b"INPUTT ")))
        # Compare all timed sends; wall-clock loading heartbeats are not replayed.
        async def line():
            return next(incoming, b"")

        writer = SimpleNamespace(write=Mock(), drain=AsyncMock())
        peer = SimpleNamespace(slot=2, seq=0, writer=writer, close=AsyncMock(), _line=line)
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            (root/"a.trace").write_text("".join(r+"\n" for r in trace.read_text().splitlines()
                                               if int(r.split()[1]) <= 2096))
            ai = trace.with_suffix(".trace.ai")
            (root/"a.trace.ai").write_text("".join(r+"\n" for r in ai.read_text().splitlines()
                                                  if int(r.split()[1]) <= 2096))
            self.assertTrue(asyncio.run(q.stream(peer, root, root, q.manifest("f"*64), asyncio.Event())))
            logged = (root/"p2.log").read_bytes().splitlines()
            self.assertEqual(logged[-1].split()[:4], [b"CLOSE", b"2096", b"2094", b"2096"])

            def timed(lines):
                return [r.split()[2:] for r in lines if r.startswith(b"INPUTT ") and len(r.split()) == 5]

            self.assertEqual(timed(logged), timed(raw[:cut+1]))
            with self.assertRaisesRegex(ValueError, "open native"):
                q.live_edge(trace, 2094)
        self.assertFalse(q.inspect(PACE)["passed"])


if __name__ == "__main__":
    unittest.main()
