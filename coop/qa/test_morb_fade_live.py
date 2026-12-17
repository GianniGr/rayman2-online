"""Offline journals and read-only retail checks: python -B -m unittest qa.test_morb_fade_live"""
import asyncio
from collections import defaultdict
import contextlib
import io
import json
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

from net.campaign import Campaign
from net.progress import Progress
from net.test_progress import world_snapshot
from qa import morb_fade_live as fade
from qa.first_cage import cage_readers
from qa.grapple_script import matches
from qa.test_bonus_finish import application


IDS = "11 12 13 14"
AWAY = "11 12 0 14"
SPAWN = (27.6, -446.2, -101.6)


def xyz(values):
    return " ".join(map(str, values))


def capture(folder, gate=81, loss=True, *, miss=False, stranded=False, glob=False):
    """Short fixture on the real wire schema, with one tick of input latency."""
    dst = "Glob_10" if glob else "Morb_10"
    entry = (210, 1, 7) if glob else (118, 1, 7, 0, 0)
    game = Campaign(folder/"campaign.json", ["Morb_00", dst], dedicated=True)
    for sub in ("initial", "final"):
        (folder/sub).mkdir()
    for name in ("campaign.json", "campaign.json.recovery"):
        (folder/"initial"/name).write_bytes((folder/name).read_bytes())
    (folder/fade.MARKER).touch()
    logs = defaultdict(list)
    src = logs["a.trace"]
    ai = logs["a.trace.ai"]
    src.append("VISIT 1 Morb_00")
    logs["a.life.log"].append("PAUSE 1 1 0")

    def observe(t, *ops):
        for op in ops:
            ai.append(f"Morb_00 {t} {gate} 1 {op}")

    def init(t):
        src.append(f"EDGE {t} Morb_00 {gate} 26 35 0 1 2")
        observe(t, "eProc_SetBrainComputeFrequency -1", "eProc_ChangeMyComport -1",
                "eFunc_DistanceToPerso -1", "eCond_Lesser 0")

    def pin(t, seat):
        src.append(f"EDGE {t} Morb_00 {gate} 26 35 0 2 3")
        observe(t, "eFunc_DistanceToPerso -1", "eCond_Lesser 1", "eProc_SetBrainComputeFrequency -1",
                "eProc_TransparentDisplay -1", "eProc_ChangeMyComport -1", f"MORB_FADE_OWNER_SEAT {seat}")

    first, drop, absent, second = 390, 391, 393, 705
    end = second+9 if loss else first+9
    ticks = 240 if miss else end+36
    init(80)
    plane = ("eFunc_LimitRealInRange -1", "eFunc_DistanceYToPerso -1",
             "eProc_TransparentDisplay -1", "eProc_SetTransparency -1")
    if not miss:
        pin(first, 3)
        observe(first, *plane, "eCond_Lesser 0")
        if loss and not stranded:
            observe(absent+1, "MORB_FADE_REARM 2")
            init(absent+1)
            pin(second, 2)
            observe(second, *plane, "eCond_Lesser 1", "eCond_LesserOrEqual 0")
    if not miss and not stranded:
        observe(end, *plane, "eCond_Lesser 1", "eCond_LesserOrEqual 1", "eProc_SetHitPointsInit -1",
                "eFunc_GetHitPoints -1", f"eCond_IsCustomBitSet {int(glob)}",
                "eProc_SetUsedExitIdentifier -1", "eProc_ChangeMap -1",
                f"MORB_FADE_EXIT_SEAT {2 if loss else 3}")
        src.append(f"BOUNDARY {end} EXIT {dst.lower()} 0")
        logs["b.trace"].append(f"VISIT 1 {dst}")
        logs["b.life.log"].append("PAUSE 1 1 0")
        logs["transition.txt"].append(f"{end} {dst.lower()}")
        logs["transition-entry.txt"].append(f"{end} {xyz(entry)}")
        logs["exit-proof.txt"].append(f"{end} Morb_00 {dst.lower()} 0")
        raw = world_snapshot(dst, end, player=True, keys=(1173,))
        game.advance(dst, entry, prepare=Progress.prepare_transfer(raw))
        (folder/"checkpoint-state.exit").write_bytes(raw)
        (folder/"final/checkpoint-state.entry").write_bytes(raw)
        (folder/"final/entry-update.log").write_text(application(dst, raw))
        logs["final/checkpoint.log"].append(f"ENTRY {dst} PLAYER")
    else:
        end = ticks
    plan = dict(mode="direct", level="Morb_00", base=0, players=4, gate=gate, loss=loss, ticks=ticks,
                revision=fade.REVISION,
                host="f"*64, sna=fade.retail.SHA256, watch=fade.WATCH, axis=16385)
    (folder/"route.json").write_text(json.dumps(plan))
    for seat in fade.SEATS:
        logs[f"p{seat}.log"].extend([f"ID {seat}", "INPUTT 1 0 0", "TIMED 1", "HEADING 1",
                                   "ROSTER 15", "GENERATIONS "+IDS, "LEVEL 1 Morb_00"])
    pilot = fade.Pilot(gate)
    keys, prev = [0]*4, [SPAWN]*4
    for t in range(1, ticks+1):
        away = loss and t >= absent
        ids = AWAY if away else IDS
        n = t if t <= end else t-end
        level, prefix = ("Morb_00", "a.") if t <= end else (dst, "b.")
        logs[prefix+"interaction.log"].append(f"LEVEL {t} {n} {level}")
        if t > end or away:
            keys[2] = 0
        if t > end:
            keys[1] = 0
        points = [SPAWN]*4
        i = 1 if away else 2
        start, finish = (absent, second) if away else (90, first)
        frac = min(1., max(0., (t-start)/(finish-start)))
        points[i] = tuple(a+(b-a)*frac for a, b in zip(SPAWN, fade.GATES[gate]))
        if away:
            points[2] = (0, 0, 0)
        frame = dict(STATE=f"{xyz(points[0])} 1 {xyz(points[1])}",
                     EXTRA=f"8 0 0 0 0 0 {xyz(points[3])} 12 30" if away else
                           f"12 {xyz(points[2])} 12 30 {xyz(points[3])} 12 30",
                     KEYS=xyz(keys+[0]*8), MAXHP="30 30", SCENE="0", EGATE="0", LIFE="0 0 0 0 0",
                     FLAGS=xyz([0]*7), CELLS=xyz([0]*45), CREDIT="0 0 -1",
                     WORLD="12 12 1 0 49,grille,MIC_GrilleInter,14,0,0,22.556,-441.763,-132.627"
                           if t <= 90 else "12 12 0 0")
        f = {k: v.split() for k, v in frame.items()}
        driver, mask = pilot.command(t, f) if t <= end and t % 3 == 0 else (0, 0)
        samples = []
        for seat in fade.SEATS:
            j, gen = seat-1, seat+10
            if seat == 3 and loss and t > drop:
                if away:
                    samples.extend([0, 0])
                else:  # last held sample on an engine frame already in flight
                    samples.extend([gen, 131])
                    logs["native.input.log"].append(f"POLL {t} 3 131 {gen} {keys[j]} 0 OK 0")
                continue
            peer = logs[f"p{seat}.log"]
            if loss and t == drop+1:
                peer.extend(["GENERATIONS "+AWAY, "ROSTER 11"])
            if t == end+1:
                peer.append(f"LEVEL {t} {dst} {xyz(entry)}")
            seq = (t-1)//3+1
            sample = seq if t > 3 and (t <= end or t > end+3) else 0
            key = keys[j]
            samples.extend([gen, sample] if sample else [0, 0])
            if sample:
                logs["native.input.log"].append(f"POLL {t} {seat} {sample} {gen} {key} 0 OK 0")
            if key:
                lease = 2**40+seat
                logs["a.heading.log"].append(f"HEADING1 {t} {seat} {lease} Morb_00 {key} {gen} {seq} 16385 0 1")
                logs["a.movement.log"].append(
                    f"MOVE1 {t} {seat} {lease} Morb_00 {key} 29439 {key} 767 1 0 {xyz(prev[j])}")
            peer.extend([f"ACTIVE {t} {11 if away else 15}", f"SAMPLE {t} {sample}", f"LIFE {t} 0 0"])
            peer.extend(f"{k} {t} {v}" for k, v in frame.items() if k != "LIFE")
            if seat == 1 and t == 1:
                peer.append(f"DRIVERS 1 15 {IDS} {IDS}")
            if seat == 1 and loss and t == 405:
                peer.append(f"DRIVERS 405 11 {IDS} {AWAY}")
            if seat == 3 and loss and t == drop:
                peer.append(f"CLOSE {t} {gate} {first}")
            elif t % 3 == 0 and t < ticks:
                key = keys[j] = mask if seat == driver else 0
                peer.append(f"INPUTT {seq+1} {key} {t} 16385")
                logs["relay.input.log"].extend([f"RECV {t} {seat} {gen} {seq+1} {key} {t} {t} OK",
                                               f"COMMIT {t} {seat} {gen} {seq+1} {key} {t} {gen} OK"])
        logs["native.input.log"].append(f"FRAME {t} {t}")
        logs["host.world.log"].extend([f"OWNERS {t} {ids}", f"SAMPLES {t} {xyz(samples)}"])
        logs["host.world.log"].extend(f"{k} {t} {v}" for k, v in frame.items())
        prev = points
    for name, lines in logs.items():
        (folder/name).write_text("\n".join(lines)+"\n", encoding="ascii")


class PhysicalPilot(unittest.TestCase):
    def test_r17_journals_and_first_stone(self):
        folder = fade.ROOT/"buildlogs/evidence/diagnostic-morb-fade-vlh4wtm3"
        if not folder.is_dir():
            self.skipTest("r17 direct diagnostic not installed")
        report = fade.inspect(folder)
        self.assertFalse(report["passed"])
        self.assertEqual((report["revision"], report["stage"]), (1, "gate_not_reached"))
        self.assertEqual(report["errors"], ["ValueError: Interrupted party life at 2485"])
        self.assertEqual(report["owners_observed"], [])
        frames = fade.host_frames(folder)
        old = fade.Pilot(81, report["revision"])
        commands = {0: (0, 0)}
        for t in range(3, len(frames), 3):
            commands[t] = old.command(t, frames[t])
        polls = fade.mailboxes(folder, len(frames), complete=True)
        commits = fade.relay_samples(folder, frames[1]["OWNERS"])
        for seat in fade.SEATS:
            fade.peer_check(folder, seat, frames, {1: ["1", fade.MAP]}, commands,
                            polls, commits, None, None)

        # Feed the same observed prefix to the new controller. After the
        # first different request this tests decisions, not a new trajectory.
        pilot = fade.Pilot(81)
        new = {t: pilot.command(t, frames[t]) for t in range(3, 2356, 3)}
        self.assertEqual(next(t for t in new if new[t] != commands[t]), 2262)
        self.assertEqual(new[2262], (3, 2 | fade.JUMP))
        self.assertEqual(int(frames[2271]["KEYS"][2]), 2 | fade.JUMP)
        self.assertEqual(new[2283], (3, 2 | fade.JUMP))  # hold from echo, not request
        self.assertEqual(new[2286], (3, 2))
        self.assertEqual(old.reached[-1][:3], (2310, 3, 21))
        self.assertEqual(pilot.reached, old.reached[:-1])
        self.assertEqual(new[2319], (3, 0))  # brake over the stone
        self.assertEqual(commands[2331], (3, 6 | fade.JUMP))
        clips = [int(frames[t]["KEYS"][10]) >> 16 for t in (2331, 2334, 2337, 2351, 2357)]
        self.assertEqual(clips, [81, 21, 124, 2, 6])
        self.assertFalse(any(key & fade.JUMP for t, (_, key) in new.items() if t >= 2286))
        self.assertTrue(new[2331][1] & fade.UP)  # correct back towards the center

    def test_installed_crossing_faces_and_jump(self):
        if not (fade.ROOT/"patched/local.json").is_file():
            self.skipTest("local game path not configured")
        r = fade.retail
        base = r.levels()
        if not (base/r.NAME).is_file() or not (base/"Fix.sna").is_file():
            self.skipTest("retail level not installed")
        fix = fade.read_level(base, "Fix.sna")
        matches(fix, 0x6b3231, (1, 45), (14, 0x199114))  # I2 JustPressed(Jump)
        matches(fix, 0x6b41d1, (39, 0x2291618))  # I4 -> macro 33
        matches(fix, 0x6c6469, (1, 45), (14, 0x199114))
        matches(fix, 0x6c64e9, (39, 0x2291610))  # -> macro 32
        word, ptr = cage_readers(fix)

        def clip(state):
            return word(ptr(state+4)+24) & 65535

        def blend(source, target):
            for i in range(word(source+16)):
                link = ptr(source+8)+20*i
                if ptr(link+4) == target:
                    return clip(ptr(link+8))

        fall, helicopter, run = 0x4898, ptr(0x6c62c5), 0x5c0
        self.assertEqual((clip(fall), clip(helicopter), clip(run)), (81, 22, 2))
        self.assertEqual(blend(fall, helicopter), 21)
        self.assertEqual(blend(fall, run), 215)
        self.assertEqual(blend(helicopter, run), 124)
        self.assertEqual(blend(0x1748, run), 124)  # interrupted clip 21
        data = fade.read_level(base, r.NAME, {r.NAME: r.SHA256})
        word, ptr = cage_readers(data)

        def floor(mesh, part, x, y):
            face = ptr(ptr(mesh+20)+4*part)
            for j in range(word(face+4) & 65535):
                ids = struct.unpack_from("<3H", data, ptr(face+8)+6*j)
                a, b, c = [struct.unpack_from("<3f", data, ptr(mesh)+12*i) for i in ids]
                weights = [(v[0]-u[0])*(y-u[1])-(v[1]-u[1])*(x-u[0])
                           for u, v in ((b, c), (c, a), (a, b))]
                if min(weights) >= 0 and sum(weights) > 0:
                    return sum(v[2]*w for v, w in zip((a, b, c), weights))/sum(weights)

        stones = ((0xaf39c, 2), (0xad500, 0), (0xabb2c, 0), (0xad8c4, 0),
                  (0xabf54, 0), (0xac37c, 0), (0xac7a4, 1))
        pairs = list(zip(stones, stones[1:])) + [
            ((0x7d40c, 2), (0x7e90c, 4)), ((0x7e90c, 3), (0x83f08, 3))]
        self.assertEqual(len(fade.STONES+fade.WALLS), len(pairs))
        for legs, faces in zip(fade.STONES+fade.WALLS, pairs):
            for (x, y, z), face in zip(legs, faces):
                with self.subTest(point=(x, y, z)):
                    self.assertAlmostEqual(floor(*face, x, y), z, delta=.04)
                    # Check support beyond the launch window + three
                    # observed running ticks (~.47), as well as the aim.
                    self.assertIsNotNone(floor(*face, x, y+1.05))
        self.assertIsNone(floor(*stones[1], 21.876, -252.36))  # r17 tick 2355
        for face in (0x7dee8, 0x7f4e8, 0x831a8):
            self.assertEqual(word(ptr(ptr(face)+12)) >> 16, 0x40)


class Fade(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.folder = Path(tmp.name)
        capture(cls.folder)

    def reject(self, name, old, new, reason):
        path = self.folder/name
        original = path.read_bytes()
        text = path.read_text()
        self.assertTrue(old in text, f"Missing fixture row: {old}")
        try:
            path.write_text(text.replace(old, new, 1))
            with self.assertRaisesRegex(ValueError, reason):
                fade.audit(self.folder)
        finally:
            path.write_bytes(original)

    def test_owner_lost_rearmed_and_committed(self):
        report = fade.audit(self.folder)
        self.assertEqual(report["stage"], "recovered")
        self.assertEqual((report["close"], report["absent"], report["fade"]["rearm"]), (391, 393, 394))
        self.assertEqual(report["fade"]["pins"], [(390, 3), (705, 2)])
        self.assertEqual(report["peers"][3]["through"], 391)
        self.assertEqual(report["peers"][2]["through"], 750)
        self.assertEqual(report["save"]["entry"], [118, 1, 7, 0, 0])
        self.assertEqual(report["fade"]["literal"], "morb_10$01$00")

    def test_pre_recovery_direct_fade_and_other_branch(self):
        with tempfile.TemporaryDirectory() as tmp:
            capture(Path(tmp), gate=82, loss=False, glob=True)
            report = fade.audit(tmp)
            self.assertEqual(report["stage"], "transferred")
            self.assertEqual(report["fade"]["save_seat"], 3)
            self.assertIsNone(report["fade"]["rearm"])
            self.assertEqual(report["save"]["entry"], [210, 1, 7])

    def test_no_gate_and_no_rearm_are_diagnostics(self):
        for miss, stage in ((True, "gate_not_reached"), (False, "owner_lost")):
            with self.subTest(stage=stage), tempfile.TemporaryDirectory() as tmp:
                folder = Path(tmp)
                capture(folder, miss=miss, stranded=not miss)
                (folder/"diagnostic.json").write_text('{"passed": true}')
                result = fade.inspect(folder)
                self.assertFalse(result["passed"])
                self.assertEqual(result["stage"], stage)
                self.assertEqual(set(result["closest"][3]), {81, 82})
                self.assertEqual(result["sightings"][49]["active"], 90)
                self.assertEqual(result["sightings"][81]["listed"], 0)
                self.assertEqual(result["ai"][81]["eCond_Lesser=0"], 1 if miss else 2)
                self.assertGreater(result["peers"][3]["directional"], 30)
                if not miss:
                    self.assertGreater(result["peers"][2]["directional"], 30)
                    self.assertIn("approach", result)
                with patch.object(fade, "record", side_effect=AssertionError), contextlib.redirect_stdout(io.StringIO()):
                    self.assertEqual(fade.main(["--audit", tmp]), 1)

    def test_drop_requires_complete_selected_owner_before_setter(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"a.trace.ai"
            watch = fade.DropWatch(81)
            path.write_bytes(b"Morb_00 4 82 1 MORB_FADE_OWNER_SEAT 3\nMorb_00 6 81 1 MORB_FADE_OWNER_SEAT 3\n")
            self.assertIsNone(watch.poll(path, 6))
            watch = fade.DropWatch(81)
            path.write_bytes(b"Morb_00 6 81 1 MORB_FADE_OWNER_SEAT 3")
            self.assertIsNone(watch.poll(path, 6))
            with path.open("ab") as out:
                out.write(b"\n")
            self.assertIsNone(watch.poll(path, 5))
            self.assertEqual(watch.poll(path, 6), 6)
            with path.open("ab") as out:
                out.write(b"Morb_00 6 81 1 eProc_SetHitPointsInit -1\n")
            self.assertIsNone(fade.DropWatch(81).poll(path, 6))

    def test_recording_closes_only_the_owner_on_a_complete_wire_pair(self):
        class FakePeer:
            slot, seq, closed = 3, 0, False

            def __init__(self):
                self.writer, self.sent = self, []
                self.lines = iter([b"LEVEL 1 Morb_00\n", b"WORLD 1 12 12 0 0\n",
                                   b"WORLD 2 12 12 0 0\n", b"WORLD 3 12 12 0 0\n", b""])

            def write(self, data):
                self.sent.append(data)

            async def drain(self):
                pass

            async def _line(self):
                return next(self.lines)

            async def close(self):
                self.closed = True

        for loss in (False, True):
            with self.subTest(loss=loss), tempfile.TemporaryDirectory() as tmp:
                root, peer = Path(tmp), FakePeer()
                (root/"a.trace.ai").write_text("Morb_00 3 81 1 MORB_FADE_OWNER_SEAT 3\n")
                asyncio.run(fade.stream(peer, root, root, dict(gate=81, loss=loss, ticks=180)))
                self.assertEqual(peer.closed, loss)
                self.assertEqual((root/"p3.log").read_text().splitlines()[-1],
                                 "CLOSE 3 81 3" if loss else "INPUTT 2 0 3 16385")
                self.assertEqual(len(peer.sent), 2 if loss else 3)

    def test_stale_rearm_and_exit_cannot_pass(self):
        for old, new, reason in (
                ("MORB_FADE_REARM 2", "MORB_FADE_REARM -2", "REARM"),
                ("Morb_00 394 81 1 MORB_FADE_REARM", "Morb_00 393 81 1 MORB_FADE_REARM", "rearm"),
                ("81 1 MORB_FADE_REARM", "82 1 MORB_FADE_REARM", "Sibling"),
                ("MORB_FADE_OWNER_SEAT 2", "MORB_FADE_OWNER_SEAT 3", "OWNER_SEAT"),
                ("MORB_FADE_EXIT_SEAT 2", "MORB_FADE_EXIT_SEAT 0", "EXIT_SEAT"),
                ("eFunc_DistanceYToPerso", "eFunc_DistanceToPerso", "DistanceY"),
                ("eCond_LesserOrEqual 1", "eCond_LesserOrEqual 0", "LimitReal"),
                ("eProc_SetHitPointsInit", "eProc_SetHitPoints", "SetHitPointsInit"),
                ("eProc_ChangeMap -1", "eProc_ChangeMapNoAutosave -1", "ChangeMap"),
                ("Morb_00 394 81 1 MORB_FADE_REARM",
                 "Morb_00 393 81 1 eProc_SetHitPointsInit -1\nMorb_00 394 81 1 MORB_FADE_REARM", "Stale I3")):
            with self.subTest(new=new):
                self.reject("a.trace.ai", old, new, reason)
        self.reject("a.trace", "EDGE 394 Morb_00 81 26 35 0 1 2\n", "", "edges")
        self.reject("a.trace", "EXIT morb_10", "TEST_EXIT morb_10", "natural EXIT")

    def test_real_vacancy_and_timed_witnesses_required(self):
        self.reject("p3.log", "CLOSE 391", "CLOSE 389", "close")
        self.reject("p1.log", "DRIVERS 405 11", "DRIVERS 405 15", "driver")
        self.reject("p4.log", "ROSTER 11", "ROSTER 15", "ROSTER")
        self.reject("p4.log", "GENERATIONS "+AWAY, "GENERATIONS "+IDS, "GENERATIONS")
        self.reject("p2.log", "ACTIVE 394 11", "ACTIVE 394 15", "ACTIVE")
        self.reject("p2.log", "WORLD 710 12", "WORLD 710 10", "WORLD")
        self.reject("host.world.log", "OWNERS 394 "+AWAY, "OWNERS 394 "+IDS, "roster")
        self.reject("host.world.log", "SAMPLES 392 11 131 12 131 13 131", "SAMPLES 392 11 131 12 131 13 999",
                    "unbound sample")
        self.reject("p3.log", "INPUTT 31 8 90 16385", "INPUTT 31 8 90 1", "timed command")
        self.reject("native.input.log", "POLL 91 3 31 13", "POLL 91 3 31 21", "unbound")
        self.reject("relay.input.log", "COMMIT 90 3 13 31", "COMMIT 90 3 19 31", "lease")
        self.reject("a.movement.log", str(2**40+3), "3", "lease")
        path = self.folder/"a.heading.log"
        original = path.read_bytes()
        try:
            path.write_text("".join(line for line in path.read_text().splitlines(True)
                                    if not 300 <= int(line.split()[1]) <= 390))
            with self.assertRaisesRegex(ValueError, "timed travel"):
                fade.audit(self.folder)
        finally:
            path.write_bytes(original)

    def test_transition_and_save_are_independent_requirements(self):
        self.reject("exit-proof.txt", "morb_10 0", "morb_10 1", "natural transition")
        self.reject("transition-entry.txt", "118 1 7 0 0", "118 1 7 1 0", "branch")
        self.reject("b.interaction.log", "LEVEL 715 1", "LEVEL 715 2", "clock")
        self.reject("final/entry-update.log", "APPLIED 1", "APPLIED 0", "application")
        self.reject("final/checkpoint.log", "ENTRY", "REJECT", "PLAYER")
        path = self.folder/"checkpoint-state.exit"
        original = path.read_bytes()
        try:
            path.write_bytes(original+b"x")
            with self.assertRaisesRegex(ValueError, "transfer mismatch"):
                fade.audit(self.folder)
        finally:
            path.write_bytes(original)


if __name__ == "__main__":
    unittest.main()
