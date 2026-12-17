"""Offline control and parser tests. No host, sockets, save writer or native awards."""
import asyncio
import contextlib
import hashlib
import io
import json
import math
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

from qa import cage_drop_live as drop
from qa.cage_profiles import LEVELS
from qa.controls_live import Frame, IDLE
from qa.first_cage import cage_readers
from qa.grapple_script import matches, read_level
from qa.mask_profiles import levels


def frame(t, pos, mask=0, yaw=32769):
    return Frame(t, (pos,)*4, (0, mask, 0, 0), (yaw,)*4)


class Controls(unittest.TestCase):
    def test_explicit_modes_and_budget(self):
        opts = drop.parse_args(["--checkpoint", "earned"])
        self.assertEqual((opts.checkpoint, opts.seat, opts.limit), (Path("earned"), 2, 1800))
        for args in ([], ["--audit", "a", "--checkpoint", "b"], ["--audit", "a", "--seat", "4"],
                     ["--checkpoint", "b", "--limit", "2401"], ["--checkpoint", "b", "--seat", "0"],
                     ["--checkpoint", "b", "--diagnose"]):
            with self.subTest(args=args), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                drop.parse_args(args)

    def test_legacy_applied_jump_aim_and_release(self):
        p = drop.Pilot(2, revision=1)
        p.cells = [0]*45
        pos = (-178.6, 499.1, 12.37)
        for t in range(1, 45):
            self.assertEqual(p.step(drop.LEVEL, frame(t, pos), True, IDLE), IDLE)
        self.assertEqual(p.step(drop.LEVEL, frame(45, pos), True, IDLE), (0, 6, 0, 0))
        self.assertTrue(p.step(drop.LEVEL, frame(46, (-177.5, 500, 12.37)), True, IDLE)[1] & drop.JUMP)
        for t in range(47, 69):
            pos = (-177.5+(t-46)*.12, 500+(t-46)*.2, 12.37+(t-46)*.19)
            held = drop.JUMP if 50 <= t < 67 else 0
            cmd = p.step(drop.LEVEL, frame(t, pos, held), True, (6 << 16,)*4)
            self.assertEqual(bool(cmd[1] & drop.JUMP), t < 67)
            self.assertEqual(bool(cmd[1] & drop.FIRE), t == 68)
        p.cells[26] |= 0x800
        self.assertFalse(p.step(drop.LEVEL, frame(69, pos), True, IDLE)[1] & drop.FIRE)
        self.assertIsNone(p.stop)
        self.assertIsNone(p.contact)
        p.cells[0] |= 0x100
        for t in range(70, 116):
            self.assertEqual(p.step(drop.LEVEL, frame(t, pos), True, IDLE), IDLE)
        self.assertEqual(p.stop, "observation_end")

    def test_no_blind_retries_after_lost_jump_or_fall(self):
        p = drop.Pilot(2)
        p.cells = [0]*45
        p.started = 1
        p.phase = "shoot"
        for t in range(2, 15):
            cmd = p.step(drop.LEVEL, frame(t, (-176, 500, 12.37)), True, IDLE)
        self.assertEqual((cmd, p.stop, p.shots), (IDLE, "jump_unapplied", []))
        p = drop.Pilot(2)
        self.assertEqual(p.step(drop.LEVEL, frame(1, (-176, 504, 8)), True, IDLE), IDLE)
        self.assertEqual(p.stop, "missed_ledge")

    def test_revision2_bank_shot_waits_for_native_hp_echo_and_apex_then_landing(self):
        p = drop.Pilot(2, revision=2)
        p.phase, p.started = "aim", 1
        cells = [0]*45

        def step(t, hp, z=12.37, mask=0, clip=0):
            actor = f"53,Cage,ARG_CageLums,14,{hp},0,-173.798,511.578,20.5795".encode()
            p.observe(dict(tick=t, cells=cells), [b"0"]*4+[actor])
            return p.step(drop.LEVEL, frame(t, (-176, 498, z), mask, 31100), True, (clip << 16,)*4)[1]

        for t in range(2, 15):
            self.assertEqual(step(t, 0), 0)
        self.assertEqual(step(15, 1), drop.JUMP)
        self.assertEqual(step(16, 1), drop.JUMP)
        for t in range(17, 52):
            age = t-17
            z = 12.37+min(age*.2, 4.8)
            mask = drop.JUMP if age < 19 else 0
            cmd = step(t, 1, z, mask, 4)
            self.assertEqual(bool(cmd & drop.JUMP), age < 17)
            self.assertEqual(bool(cmd & drop.FIRE), 27 <= age < 35)
        self.assertEqual((p.awake, p.damaged, p.shots), (15, 15, [44]))
        cells[26] |= drop.RESCUE
        for t in range(52, 94):
            self.assertEqual(step(t, 0, max(13, 17.17-.15*(t-52))), 0)
        self.assertEqual(p.phase, "shoot")  # clip zero, still above the bank
        for t in range(94, 101):
            self.assertEqual(step(t, 0), 0)
        self.assertEqual((p.phase, p.contact, p.stop), ("runup", None, None))
        self.assertTrue(step(101, 0) & 15)

    def test_r19_stalled_lines_correct_before_hp_and_out_of_range_moves_closer(self):
        for x, y, yaw in ((-176.029266, 497.305267, 32068), (-176.29892, 497.44339, 32070),
                          (-176.5, 495.4, 31000)):
            with self.subTest(x=x):
                p = drop.Pilot(2)
                p.phase, p.started, p.hp, p.cells = "aim", 1, 0, [0]*45
                pos = (x, y, 12.3717527)
                for t in range(2, 9):
                    self.assertEqual(p.step(drop.LEVEL, frame(t, pos, yaw=yaw), True, IDLE), IDLE)
                self.assertEqual(p.phase, "lineup")
                self.assertFalse(p.jumps)
                cmd = p.step(drop.LEVEL, frame(9, pos, yaw=yaw), True, IDLE)
                self.assertTrue(cmd[1] & 15)
                if y < 496:
                    self.assertTrue(cmd[1] & drop.DOWN)
                else:
                    self.assertGreater(p.lead, 4)
                    self.assertGreater(p.turn, -177.15)

    def test_active_zero_hp_probes_then_reaims_without_claiming_wake_or_credit(self):
        p = drop.Pilot(2)
        p.phase, p.started = "aim", 1
        cells = [0]*45

        def step(t, age=None, yaw=31261, actor="14,0"):
            world = [b"0"]*4
            if actor:
                world.append(f"53,Cage,ARG_CageLums,{actor},0,-173.798,511.578,20.5795".encode())
            p.observe(dict(tick=t, cells=cells), world)
            held, z = 0, 12.3717527
            if age is not None:
                z += min(4.9, age*.2, (72-age)*.2)
                held = drop.JUMP if age < 19 else 0
            return p.step(drop.LEVEL, frame(t, (-176.06, 496.84, z), held, yaw), True, IDLE)[1]

        for t in range(2, 15):
            self.assertEqual(step(t, actor=None if t < 10 else "10,0"), 0)
        # Two-tick jump echo, then a late physical release. Simulate a
        # focus turn on jump two that misses despite <5 degrees yaw error.
        for attempt in range(3):
            start = 15+81*attempt
            for t in range(start, start+81):
                age = t-start-2
                yaw = 32068 if attempt == 1 and 27 <= age <= 31 else 31261
                cmd = step(t, age if 0 <= age < 72 else None, yaw)
                self.assertEqual(bool(cmd & drop.JUMP), age < 17)
                self.assertEqual(bool(cmd & drop.FOCUS), attempt == 1 and age < 35)
                self.assertEqual(bool(cmd & drop.FIRE), attempt != 1 and 27 <= age < 35)
        self.assertEqual(p.shots, [44, 206])
        self.assertEqual((p.phase, p.lineup), ("lineup", drop.NEAR_LINEUP))
        self.assertEqual((p.awake, p.damaged, p.rescue, p.contact, p.stop), (None,)*5)

    def test_zero_after_damage_does_not_rearm_or_count_as_rescue(self):
        p = drop.Pilot(2)
        p.phase, p.started = "aim", 1
        for t in range(2, 20):
            hp = 1 if t == 2 else 0
            actor = f"53,Cage,ARG_CageLums,14,{hp},0,-173.798,511.578,20.5795".encode()
            p.observe(dict(tick=t, cells=[0]*45), [b"0"]*4+[actor])
            self.assertEqual(p.step(drop.LEVEL, frame(t, (-176, 498, 12.37), yaw=31100), True, IDLE), IDLE)
        self.assertEqual((p.awake, p.damaged, p.jumps, p.rescue, p.contact), (2, 2, {}, None, None))
        p.cells[26] |= drop.RESCUE
        cmd = p.step(drop.LEVEL, frame(20, (-176, 498, 12.37), yaw=31100), True, IDLE)
        self.assertTrue(cmd[1] & 15)
        self.assertEqual((p.phase, p.rescue, p.contact, p.stop), ("runup", 20, None, None))

    def test_turn_crosses_zero_and_bad_sight_line_repositions_without_jumping(self):
        p = drop.Pilot(2)
        p.phase, p.started, p.hp, p.cells = "east", 1, 2, [0]*45
        # A heading just south of east wraps to 357 degrees.
        pos = (-177.1, 496.9, 12.37)
        self.assertEqual(p.step(drop.LEVEL, frame(2, pos, 4, 15839), True, IDLE)[1], drop.DOWN)
        pos = (-176.2, 497.8, 12.37)
        for t in range(3, 10):
            self.assertEqual(p.step(drop.LEVEL, frame(t, pos), True, IDLE), IDLE)
        self.assertEqual(p.phase, "lineup")
        self.assertFalse(p.jumps)

    def test_angled_lip_takeoff_and_clean_hover_after_rescue(self):
        p = drop.Pilot(2)
        p.phase, p.started, p.rescue = "run", 1, 2
        p.cells = [0]*45
        p.cells[26] = drop.RESCUE
        for t in range(3, 10):
            pos = (-180.7+.09*(t-3), 502.8+.11*(t-3), 12.37)
            self.assertEqual(p.step(drop.LEVEL, frame(t, pos, 6), True, IDLE)[1], 6)
        for t in range(10, 58):
            age = t-13
            pos = (-180.07+.08*(t-10), 503.57+.1*(t-10), 12.37+min(4.8, max(age*.2, 0)))
            held = 6 | (drop.JUMP if 0 <= age < 19 or age >= 39 else 0)
            cmd = p.step(drop.LEVEL, frame(t, pos, held), True, IDLE if age < 0 else (80 << 16,)*4)[1]
            self.assertEqual(bool(cmd & drop.JUMP), age < 17 or age >= 37)
            self.assertTrue(cmd & 15)
            self.assertFalse(cmd & drop.FIRE)
        self.assertEqual(p.jumps["drop"]["released"], 32)
        self.assertIsNone(p.contact)
        p.cells[0] |= 0x200
        for t in range(58, 104):
            self.assertEqual(p.step(drop.LEVEL, frame(t, pos), True, IDLE), IDLE)
        self.assertEqual(p.stop, "observation_end")

    def test_only_exact_optional_world_preview_before_primary_restore(self):
        row = b"CP2 Learn_31 2124 roster\n"
        preview = "PREVIEW CP2 Learn_31 2124 roster WORLD"
        restore = "RESTORE CP2 Learn_31 2124 roster WIPE"
        drop.restore_log([restore], row)
        drop.restore_log([preview, restore], row)
        for events in ([preview], [restore, preview], [preview, preview, restore],
                       [preview.replace("2124", "2213"), restore], [restore.replace("WIPE", "PREVIOUS")],
                       [restore, "CAPTURE CP2 Learn_31 2222 roster PLACEMENT"]):
            with self.subTest(events=events), self.assertRaises(RuntimeError):
                drop.restore_log(events, row)
        for revision in (True, 0, 2.0, 4):
            with self.subTest(revision=revision), self.assertRaises(RuntimeError):
                drop.Pilot(1, revision=revision)

    def test_failed_attempt_retains_diagnostics_and_does_not_change_source(self):
        async def fail(folder, start, pilot):
            (folder/"partial.trace").write_text("VISIT 1 Learn_31\n")
            pilot.stop = "missed_ledge"
            raise RuntimeError("interrupted")

        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            source = root/"buildlogs/evidence/earned"
            source.mkdir(parents=True)
            (source/"campaign.json").write_bytes(b"source")
            manifest = dict(source="earned", files=drop.route.hashes(source), base=2213)
            with patch.object(drop, "ROOT", root), patch.object(drop, "host_hash", return_value="hash"), \
                    patch.object(drop, "source_proof", return_value=(manifest, None)), \
                    patch.object(drop, "attempt", fail), contextlib.redirect_stdout(io.StringIO()), \
                    self.assertRaisesRegex(RuntimeError, "interrupted"):
                asyncio.run(drop.record(drop.parse_args(["--checkpoint", str(source)])))
            folder, = source.parent.glob("cage-drop-*")
            self.assertTrue((folder/"partial.trace").is_file())
            self.assertEqual(json.loads((folder/"start.json").read_bytes())["revision"], 3)
            result = json.loads((folder/"summary.json").read_bytes())
            self.assertEqual((result["complete"], result["stop"]), (False, "missed_ledge"))
            self.assertIn("interrupted", result["error"])
            self.assertEqual(drop.route.hashes(source), manifest["files"])

    def test_wire_rejects_rebinding_any_seat_and_divergent_credit(self):
        samples, wire = {}, []
        for t in (101, 102):
            world = f"WORLD {t} 12 12 0 0"
            samples[t] = dict(tick=t, level="learn_31", world_sha256=[hashlib.sha256(world.encode()).hexdigest()]*4,
                              xyz=[[-178, 499, 12]]*4, held=[0]*4, pose=[0]*4, yaw=[0]*4, sent=[0]*4,
                              hp=[12]*4, scene=0, gate=0, flags=[0]*7, cells=[0]*45, credit=[0, 0, -1])
            wire.extend([f"LIFE {t} 0 0", f"OWNERS {t} 1 17 3 4", f"CREDIT {t} 0 0 -1",
                         f"STATE {t} -178 499 12 1 -178 499 12",
                         f"EXTRA {t} 12 -178 499 12 12 30 -178 499 12 12 30",
                         f"SAMPLES {t}"+" 0"*8, f"KEYS {t}"+" 0"*12, f"FLAGS {t}"+" 0"*7,
                         f"CELLS {t}"+" 0"*45, f"SCENE {t} 0", f"EGATE {t} 0", world])
        record = (100, b"CP2 Learn_31 100"+b" -178 499 12"*4)
        with tempfile.TemporaryDirectory() as work, patch.object(drop.transport, "writes", return_value={}):
            for old, new, reason in (("1 17 3 4", "1 17 3 8", "Lost seat"),
                                     ("CREDIT 102 0", "CREDIT 102 1", "disagreement")):
                data = "\n".join(wire)+"\n"
                if old.startswith("1 "):
                    old, new = "OWNERS 102 "+old, "OWNERS 102 "+new
                (Path(work)/"session.world.log").write_text(data.replace(old, new))
                with self.assertRaisesRegex(RuntimeError, reason):
                    drop.replay(Path(work), {"seat": 2}, record, samples)


class HistoricalEvidence(unittest.TestCase):
    def test_revision3_wake_and_leased_reflections_within_shared_frames(self):
        cases = (
            ("mdklv7yq", 2, 2124, None, 0, [2440, 2518, 2592, 2784, 2860, 2936],
             [2463, 2541, 2615, 2799, 2875, 2951]),
            ("_jx9zzil", 1, 2213, 2380, 245, [2402, 2477, 2552, 2737, 2812, 2887, 3084],
             [2425, 2500, 2575, 2752, 2827, 2902, 3107]),
        )
        for stem, seat, base, awake, polls, launches, turns in cases:
            folder = drop.ROOT/"buildlogs/evidence"/("cage-drop-"+stem)
            with self.subTest(stem=stem), contextlib.redirect_stdout(io.StringIO()):
                if not (folder/"frames.jsonl").exists():
                    self.skipTest("r19 capture unavailable")
                result = drop.audit(folder, diagnose=True)
                self.assertEqual((result["revision"], result["seat"], result["restored"], result["shared_ticks"]),
                                 (3, seat, base, 900))
                self.assertEqual((result["complete"], result["stop"], result["awake"], result["damaged"],
                                  result["rescue_bit"], result["drop_bit"]), (False, "limit", awake, None, None, None))
                diag = result["diagnosis"]
                self.assertEqual(diag["set_hp"], [awake] if awake else [])
                self.assertEqual(diag["cage_events"], ["CAGE_RULE Learn_31 167 53 1 2 0 0".split()] if awake else [])
                self.assertEqual((diag["ai_calls"], diag["hit_polls"], diag["hits"], diag["impacts"]),
                                 (994 if awake else 0, polls, [], None))
                shots = diag["shots"]
                self.assertEqual([s["launch"] for s in shots], launches)
                self.assertEqual([s["wall"]["turn"] for s in shots], turns)
                self.assertEqual(len(result["shots_requested"]), len(shots))
                for request, shot in zip(result["shots_requested"], shots):
                    self.assertLess(request, shot["fire"])
                    self.assertEqual(shot["launch"]-shot["fire"], 6)
                    self.assertGreater(shot["closest_zde"], 3.30)
                    self.assertLess(shot["wall"]["residual"], .000025)

    def test_r19_raw_stalls_and_revision3_brake_on_the_same_observations(self):
        for stem, seat, base, brake in (("9w2q9rr2", 2, 2124, 2268), ("s1r70pv_", 1, 2213, 2356)):
            folder = drop.ROOT/"buildlogs/evidence"/("cage-drop-"+stem)
            with self.subTest(stem=stem), contextlib.redirect_stdout(io.StringIO()):
                if not (folder/"frames.jsonl").exists():
                    self.skipTest("r19 capture unavailable")
                result = drop.audit(folder)
                self.assertEqual((result["revision"], result["seat"], result["restored"], result["shared_ticks"]),
                                 (2, seat, base, 900))
                self.assertEqual((result["complete"], result["stop"], result["phase"], result["awake"],
                                  result["jumps"], result["shots_requested"], result["rescue_bit"], result["drop_bit"]),
                                 (False, "limit", "aim", None, {}, [], None, None))
                # Only compare the observed prefix through the first different
                # command. The rest of the capture belongs to the old pilot.
                p = drop.Pilot(seat)
                i = seat-1
                with (folder/"frames.jsonl").open() as stream, next(folder.glob("*.world.log")).open("rb") as host:
                    recorded = {r["tick"]: r for r in map(json.loads, stream)}
                    native = drop.hub.host_frames(host, base+1, brake)
                    for row in recorded.values():
                        p.observe(row, next(native)[b"WORLD"])
                        f = Frame(row["tick"], row["xyz"], tuple(row["held"]), row["yaw"])
                        cmd = p.step(drop.LEVEL, f, True, row["pose"])
                        if list(cmd) != row["sent"]:
                            break
                self.assertEqual((f.tick, row["sent"][i], cmd, p.phase, p.hp), (brake, drop.DOWN, IDLE, "aim", 0))
                # Project the last DOWN tick using this seat's observed brake
                # latency. No assumption about motion after release.
                release = 1+max(t for t, r in recorded.items() if r["sent"][i])
                echo = 1+max(t for t, r in recorded.items() if r["held"][i])
                projected = recorded[brake+echo-release-1]
                yaw = drop.facing(projected["yaw"][i])
                miss, clear = drop.sight_line(projected["xyz"][i], yaw)
                self.assertTrue(clear)
                self.assertLess(abs(miss), .4)

    def test_r18_raw_replays_still_fail_at_the_ledge(self):
        root = drop.ROOT/"buildlogs/evidence"
        for stem, seat, base, ticks, awake, shots in (
                ("9e0foan3", 2, 2124, 208, None, [2211]),
                ("ql2n0kyp", 1, 2213, 213, 2375, [2300, 2417])):
            folder = root/("cage-drop-"+stem)
            with self.subTest(stem=stem), contextlib.redirect_stdout(io.StringIO()):
                if not (folder/"frames.jsonl").exists():
                    self.skipTest("r18 capture unavailable")
                result = drop.audit(folder)
                self.assertEqual((result["revision"], result["seat"], result["restored"], result["shared_ticks"]),
                                 (1, seat, base, ticks))
                self.assertEqual((result["complete"], result["stop"], result["awake"], result["shots_requested"]),
                                 (False, "missed_ledge", awake, shots))
                self.assertIsNone(result["rescue_bit"])
                self.assertIsNone(result["drop_bit"])


class BankGeometry(unittest.TestCase):
    def test_reversal_requires_corresponding_triangle_and_consecutive_velocities(self):
        # _jx9zzil first reversal; displace the same bounce along the
        # plane, change its outgoing velocity, or remove a sample.
        track = [(2424, (-174.172943, 507.861389, 18.7850571)),
                 (2425, (-174.096146, 508.270905, 18.7850571)),
                 (2426, (-173.990387, 507.901520, 18.5771179)),
                 (2427, (-173.879776, 507.5578, 18.3691788))]
        self.assertEqual(drop.wall_reflection(track)["turn"], 2425)
        dx = 10
        dy = -dx*drop.NORMAL[0]/drop.NORMAL[1]
        self.assertIsNone(drop.wall_reflection([(t, (x+dx, y+dy, z)) for t, (x, y, z) in track]))
        self.assertIsNone(drop.wall_reflection(track[:3]+[(2427, (-174, 507.6, 18.57))]))
        self.assertIsNone(drop.wall_reflection(track[:3]+[(2428, track[3][1])]))

    def test_retail_collision_links_and_hidden_bank_zdr(self):
        name = "Learn_31/Learn_31.sna"
        if not (drop.ROOT/"patched/local.json").exists() or not (levels()/name).exists():
            self.skipTest("Learn_31 unavailable")
        data = read_level(levels(), name, {name: LEVELS[drop.MAP]})
        word, ptr = cage_readers(data)

        def sector(std):
            return ptr(ptr(ptr(ptr(std+12)+4)+32))

        def links(so, offset=48):
            # SCT/Sector.h: graphics nodes have an extra LOD/mode word.
            anchor = ptr(so+4)+offset
            cursor = anchor
            result = []
            for _ in range(word(anchor+8)):
                node = ptr(cursor)+(4 if offset == 36 else 0)
                result.append(ptr(node))
                cursor = node+4
            return result

        bank, cage, back = sector(0xc735), sector(0xf6bd), sector(0x104a5)  # #38, #53, #55
        self.assertEqual((bank, cage, back), (0x28530, 0x27e14, 0x2be10))
        self.assertIn(cage, links(bank, 36))
        self.assertIn(cage, links(bank, 60))
        self.assertEqual(links(bank), [0x2cf54])
        self.assertEqual(links(cage), [back])
        self.assertIn(cage, links(back))
        self.assertEqual(sector(0x12959), sector(0x157b5))  # #60 return placement and #78
        self.assertEqual(links(sector(0x12959)), [0x2c630])
        # IPO -> physical object -> physical collide set -> ZDR. The
        # rendered surround next to it doesn't even have a collide set.
        self.assertEqual(word(ptr(ptr(0x28634+4))+4), 0)
        ipo = 0x28738
        self.assertEqual((ptr(ipo+28), word(ipo+48)), (bank, 0x16))
        mesh = ptr(ptr(ptr(ptr(ipo+4))+4)+12)
        face = ptr(ptr(mesh+20))
        self.assertEqual((ptr(mesh), face), (0x44cd8, 0x44e00))
        ids = struct.unpack_from("<3H", data, ptr(face+8)+6)
        self.assertEqual(ids, (3, 1, 4))
        for i, point in zip(ids, drop.WALL):
            self.assertLess(math.dist(struct.unpack_from("<3f", data, ptr(mesh)+12*i), point), .00001)
        self.assertLess(math.dist(struct.unpack_from("<3f", data, ptr(face+16)+12), drop.NORMAL), .000001)
        self.assertEqual(word(0xf6bd+36), 0xec1001)
        matches(data, 0xe3d7f+193*8, (4, 174), (12, 13), (12, 0))  # I1 clears unseen freeze
        so = ptr(0xf6bd+12)
        origin = struct.unpack_from("<3f", data, ptr(so+36)+4)
        center, radius = self.zde(data, ptr(so+4))
        self.assertEqual((center, radius), ((0, 0, -1), 1.5))
        self.assertLess(math.dist(tuple(a+b for a, b in zip(origin, center)), drop.CAGE_ZDE), .00001)

    def zde(self, data, obj):
        word, ptr = cage_readers(data)
        zones = ptr(ptr(obj+20)+4)
        geo = ptr(ptr(zones)+4)
        self.assertEqual((word(zones+8), word(geo+44), word(ptr(geo+16)) & 65535), (1, 0x10001, 7))
        sphere = ptr(ptr(ptr(geo+20)))
        return struct.unpack_from("<3f", data, ptr(geo)), struct.unpack_from("<f", data, sphere)[0]

    def test_retail_projectile_mask_and_zde(self):
        if not (drop.ROOT/"patched/local.json").exists() or not (levels()/"Fix.sna").exists():
            self.skipTest("Fix unavailable")
        data = read_level(levels(), "Fix.sna")
        _, ptr = cage_readers(data)
        self.assertTrue(data.startswith(b"Alw_Projectile_Rayman\0", ptr(0x147c4+4)+80))
        center, radius = self.zde(data, 0x147c4)
        self.assertEqual(center, (0, 0, 0))
        self.assertAlmostEqual(radius, 1.2)
        matches(data, 0x701209, (4, 22), (11, 19), (12, 1), (17, 1))


class NativeEvidence(unittest.TestCase):
    def setUp(self):
        # Parser vectors only. Wire and native clocks are intentionally different.
        self.wire = {t: 2213+t for t in range(1, 91)}
        self.rescue = dict(hit=2235, grant=2235, words=[384, 2432], ordinal=[2, 3])
        self.lines = [
            "GLUM Learn_31 30 2 17 2 53 844 10 1 49 48 255 0 4 1".split(),
            "GLUM Learn_31 30 2 17 1 53 844 9 1 48 47 0 1 5 2".split(),
        ]
        self.samples = {}
        for t in self.wire.values():
            cells = [0]*45
            cells[26] = 384 if t < 2235 else 2432
            cells[0] = 64 if t < 2243 else 832
            flags = [2, 0, 255 if t < 2243 else 1, 2 if t < 2235 else 3, 0, 0, 0]
            self.samples[t] = dict(cells=cells, flags=flags, credit=[3, 0, -1] if t < 2243 else [5, 0, 2],
                                   held=[0, 32 if t == 2220 else 0, 0, 0], xyz=[drop.CAGE]*4)
        first = self.samples[2214]
        self.baseline = first["flags"]+first["cells"], first["credit"]

    def check_awards(self):
        return drop.awards(self.lines, self.wire, self.samples, self.rescue, 2, 17, self.baseline)

    def test_flight_requires_bank_support_separate_applied_edges_and_driven_hover(self):
        p = drop.Pilot(2)
        bank = (-176, 498, 12.37)
        lip = (-180, 503.6, 12.37)
        p.jumps = dict(shot1=dict(request=2, applied=4, released=22, fire=31, takeoff=bank),
                       drop=dict(request=120, applied=122, released=141, takeoff=lip))
        frames = {t: frame(t, bank) for t in range(1, 186)}
        frames[4] = frame(4, bank, drop.JUMP)
        frames[36] = frame(36, (-176, 498, 17.2), drop.FIRE)
        for t in range(117, 186):
            age = max(t-122, 0)
            pos = (-180+.075*age, 503.6+.09*age, 12.37+min(age*.2, 4.5))
            frames[t] = frame(t, pos, 6 | (drop.JUMP if 122 <= t < 141 or t >= 161 else 0))
        samples = {t: dict(pose=[80 << 16]*4) for t in frames}
        ground = {2, 3, 117, 118, 119, 120, 121}
        axes = set(range(117, 186))

        def verify():
            drop.flight_proof(p, frames, samples, axes, ground, dict(fire=36, grant=68), [dict(tick=185)])

        verify()
        for tick in (3, 119, 121):
            ground.remove(tick)
            with self.subTest(tick=tick), self.assertRaises(RuntimeError):
                verify()
            ground.add(tick)
        axes.difference_update(range(161, 186))
        with self.assertRaisesRegex(RuntimeError, "driven hover"):
            verify()

    def test_reversed_native_contacts_same_tick_wrap_and_distinct_cage_credit(self):
        contacts = self.check_awards()
        self.assertEqual([(c["tick"], c["key"], c["yellow"]) for c in contacts],
                         [(2243, 10, 1), (2243, 9, 2)])
        self.lines.insert(0, "CONTACT Learn_31 22 53 2 2 1 3 1 -1".split())
        with self.assertRaisesRegex(RuntimeError, "CREDIT"):
            self.check_awards()
        for t, row in self.samples.items():
            if t >= 2235:
                row["credit"][1] = 1
        self.assertEqual(self.check_awards(), contacts)

    def test_each_glum_field_is_bound_and_missing_receipts_cannot_pass(self):
        for index, value in enumerate("CONTACT Learn_30 22 1 18 1 54 843 11 5 50 47 254 1 5 2".split()):
            old = self.lines[0][index]
            with self.subTest(index=index), self.assertRaises(RuntimeError):
                self.lines[0][index] = value
                self.check_awards()
            self.lines[0][index] = old
        self.lines.pop()
        with self.assertRaisesRegex(RuntimeError, "CREDIT"):
            self.check_awards()
        self.lines.clear()
        for t, row in self.samples.items():
            if t >= 2243:
                row.update(credit=[3, 0, -1])
                row["cells"][0] = 64
                row["flags"][2] = 255
        with self.assertRaisesRegex(RuntimeError, "Missing sustained"):
            self.check_awards()

    def test_premature_lost_and_extra_bits_or_counter_drift(self):
        for t, key, index, bit in ((2234, "cells", 26, 2048), (2235, "flags", 3, 1),
                                   (2242, "cells", 0, 256), (2243, "flags", 2, 1),
                                   (2243, "cells", 0, 1024), (2244, "credit", 0, 1),
                                   (2245, "credit", 2, 1), (2246, "cells", 26, 2048),
                                   (2303, "cells", 0, 512)):
            with self.subTest(t=t), self.assertRaisesRegex(RuntimeError, "World or CREDIT"):
                self.samples[t][key][index] ^= bit
                self.check_awards()
            self.samples[t][key][index] ^= bit
        self.baseline[0][7] |= 256
        with self.assertRaisesRegex(RuntimeError, "Preowned"):
            self.check_awards()

    def test_owned_break_requires_live_shot_lease_fire_and_native_i7(self):
        visit = dict(rows=[(line, 22, ("Learn_31", 53, 25, 34, 0, old, new))
                           for line, (old, new) in enumerate(((5, 3), (3, 7), (7, 8), (8, 4)))])
        records = {
            "run.interaction.log": ["CAGE_RULE Learn_31 22 53 5 4 2 1",
                                    "CAGE_GRANT Learn_31 22 53 844 384 2432 2 3"],
            "run.impact.log": ["IMPACT Learn_31 20 53 25 34 CWRITE 10 2 1",
                               "IMPACT Learn_31 22 53 25 34 CREAD 10 2 1"],
            "shot.log": ["SHOT Learn_31 9 ALLOC 1 30 0 2 17 1 projectiles Alw_Projectile_",
                         "SHOT Learn_31 20 RELEASE 1 30 0 2 17 1 _ _"],
        }

        def verify(lease=17):
            with patch.object(drop, "rows", lambda path: [r.split() for r in records[path.name]]):
                return drop.owned_break(Path("run.trace"), visit, self.wire, self.samples, 2, lease)

        self.assertEqual(verify()["grant"], 2235)
        with self.assertRaisesRegex(RuntimeError, "leased"):
            verify(18)
        self.samples[2220]["held"][1] = 0
        with self.assertRaisesRegex(RuntimeError, "FIRE"):
            verify()
        visit["rows"].pop(1)
        with self.assertRaisesRegex(RuntimeError, "I7"):
            verify()

    def test_pool_lifetimes_and_physical_proximity(self):
        log = ["FRAME 2 2234", "SPAWN 2 80 7 Lums Alw_Lums_Model", "SPAWN 2 81 8 Lums Alw_Lums_Model",
               "PLACE 2 80 0 -174 511 20", "PLACE 2 81 0 -174 511 21"]
        log += [f"FRAME 2 {t}" for t in range(2235, 2243)]
        log += ["RETIRE 2 80", "RETIRE 2 81", "FRAME 2 2243"]

        def verify():
            drop.physical(map(str.split, log), self.samples, self.rescue, self.check_awards(), 2)

        verify()
        log.insert(-3, "INCOMPLETE 2")
        with self.assertRaisesRegex(RuntimeError, "Incomplete native pool"):
            verify()
        log.pop(-4)
        log.insert(-3, "PLACE 2 81 0 -170 499 13")
        with self.assertRaisesRegex(RuntimeError, "physical"):
            verify()
        log.pop(-4)
        log.pop(-2)
        with self.assertRaisesRegex(RuntimeError, "physical"):
            verify()


if __name__ == "__main__":
    unittest.main()
