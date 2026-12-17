"""Offline Bast_20 checks using the arrival and two negative route journals."""
import contextlib
import io
import json
import math
import struct
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from campaign.compile_events import parse_trace
from net.progress import Progress
from qa import bast20_route as bast
from qa.controls_live import Frame, IDLE, ROOT
from qa.direct_teleport_profiles import cage_readers, levels, read_level
from qa.grapple_script import matches


SOURCE = ROOT/"buildlogs/evidence"/bast.SOURCE
R18 = SOURCE.parent/"bast20-route-oaakfcnr"
R19 = SOURCE.parent/"bast20-route-xt6q_cf4"


class Controls(unittest.TestCase):
    def test_revision_is_explicit_and_closed(self):
        for revision in (None, True, 0, 3, 1.0, "2"):
            with self.subTest(revision=revision), self.assertRaisesRegex(RuntimeError, "revision"):
                bast.Pilot(True, revision)

    def test_only_earned_arrival_with_fixed_driver(self):
        opts = ["--arrival", str(SOURCE)]
        self.assertTrue(bast.parse_args(opts+["--onward"]).onward)
        for invalid in ([], ["--direct"], opts+["--seat", "1"], opts+["--limit", "0"],
                        opts+["--audit", "file"], ["--audit", "file", "--onward"],
                        ["--audit-arrival", str(SOURCE), "--limit", "1200"]):
            with self.subTest(invalid=invalid), contextlib.redirect_stderr(io.StringIO()), \
                    self.assertRaises(SystemExit):
                bast.parse_args(invalid)

    def test_missing_scene_lock_and_discontinuity_never_advance(self):
        pilot = bast.Pilot()
        for t in range(1, 120):
            frame = Frame(t, (bast.HERO, bast.GUEST, bast.GUEST, bast.GUEST), IDLE, IDLE)
            self.assertEqual(pilot.step(bast.LEVEL, frame, True, IDLE), IDLE)
        self.assertIsNone(pilot.started)
        pilot.started = 120
        self.assertEqual(pilot.step(bast.LEVEL, frame._replace(tick=121), False, IDLE), IDLE)
        self.assertEqual(pilot.stop, "lost_control")
        pilot = bast.Pilot()
        pilot.started, pilot.previous = 100, bast.GUEST
        jump = frame._replace(xyz=(bast.CHECKPOINT,)*4)
        self.assertEqual(pilot.step(bast.LEVEL, jump, True, IDLE), IDLE)
        self.assertEqual((pilot.stop, pilot.reached), ("discontinuity", {}))

    def test_marker_hold_restarts_on_echo_and_never_awards_a_save(self):
        # Controller boundary only; an observation is not a MARKER_SAVE.
        for onward in (False, True):
            pilot = bast.Pilot(onward)
            pilot.started = 10
            pilot.reached["ramp"] = 60
            x, y, _ = bast.CHECKPOINT
            pilot.previous = pos = (x, y, -60.06)
            for t in range(101, 192):
                held = (0, 4, 0, 0) if t == 131 else IDLE
                frame = Frame(t, (bast.HERO, pos, bast.GUEST, bast.GUEST), held, IDLE)
                self.assertEqual(pilot.step(bast.LEVEL, frame, True, (70 << 16,)*4), IDLE)
                self.assertEqual("marker" in pilot.reached, t == 191)
            self.assertEqual(pilot.stop, None if onward else "observation_end")
            if onward:
                self.assertEqual(pilot.step(bast.LEVEL, frame._replace(tick=192), True, IDLE), (0, 4, 0, 0))
            with self.assertRaisesRegex(RuntimeError, "durable CP2"):
                bast.checkpoint(SOURCE, None, {}, pilot.snapshot(), set(), {})

    def test_wrong_storey_and_no_trapdoor(self):
        pilot = bast.Pilot(True, 1)
        pilot.started, pilot.previous = 1, bast.PANEL
        pilot.reached.update(ramp=70, marker=180, rise=230, bend=310, rim=365)
        for t in range(400, 1567):
            frame = Frame(t, (bast.HERO, bast.PANEL, bast.GUEST, bast.GUEST), IDLE, IDLE)
            self.assertEqual(pilot.step(bast.LEVEL, frame, True, IDLE), IDLE)
        self.assertEqual((pilot.bait, pilot.drop, pilot.stop), (400, None, "blocked_trapdoor"))


@unittest.skipUnless(all((p/"frames.jsonl").exists() for p in (R18, R19)), "No archived Bast_20 pair")
class Throws(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.captures = {}
        for folder in (R18, R19):
            with (folder/"frames.jsonl").open() as stream:
                rows = {r["tick"]: r for r in map(json.loads, stream)}
            path, = folder.glob("*.trace")
            visit, = parse_trace(path.read_bytes())
            clock = bast.hub.clocks([path], 1, len(rows), 0, bast.hub.ONWARD._replace(level=bast.LEVEL))
            native, events = bast.scripts(path, visit, clock)
            native["landings"] = bast.landings(path, visit, clock, native)
            cls.captures[folder] = rows, clock, native, events

    def test_archived_commands_and_stops(self):
        for folder, stop in ((R18, "blocked_trapdoor"), (R19, "lost_control")):
            start = json.loads((folder/"start.json").read_bytes())
            pilot = bast.Pilot(start["onward"], start["revision"])
            rows, clock, native, events = self.captures[folder]
            for t, r in rows.items():
                pilot.observe(r)
                frame = Frame(t, r["xyz"], tuple(r["held"]), r["yaw"])
                free = not r["scene"] and not r["gate"] and min(r["hp"]) > 0
                self.assertEqual(list(pilot.step(r["level"], frame, free, r["pose"])), r["sent"], t)
            self.assertEqual((pilot.stop, pilot.drop), (stop, None))
            with self.assertRaisesRegex(RuntimeError, "panel or door"):
                bast.trapdoor(dict(pilot.snapshot(), native=native), events, clock, {}, set(), {})

    def test_actual_landing_not_request_or_nearest_actor(self):
        _, _, old, _ = self.captures[R18]
        self.assertEqual((len(old["barrel_requests"]), old["p2_throw_reads"]), (9, []))
        # Ninth barrel is still in flight at the common watermark.
        self.assertEqual(len(old["landings"]), 8)
        self.assertTrue(all(b["panel_distance"] > 33 and b["xyz"][2] < -82 for b in old["landings"]))
        rows, _, new, events = self.captures[R19]
        self.assertEqual(new["p2_throw_reads"], new["barrel_requests"])
        self.assertEqual([(b["throw"], b["impact"]) for b in new["landings"]],
                         [(872, 979), (1028, 1129), (1180, 1279), (1336, 1435), (1492, 1591), (1648, 1747)])
        self.assertEqual([(t, r["hp"][1]) for t, r in rows.items() if t > 1 and r["hp"] != rows[t-1]["hp"]],
                         [(1132, 7), (1438, 2), (1750, 0)])
        for blast in new["landings"][2:]:
            self.assertLess(blast["panel_distance"], 1.03)
            self.assertLess(math.dist(rows[blast["active"]]["xyz"][1], blast["xyz"]), .62)
            polls = [op for t in range(blast["active"], blast["last"]+1)
                     for op in events.get(t, ()) if op[0] == "eCond_HitByCollider"]
            self.assertTrue(polls and all(v == "0" for _, v in polls))
        self.assertEqual((new["panel_writes"], new["door_checks"]), ([], []))

    def test_blast_near_stationary_guest_cannot_certify_escape(self):
        rows, clock, native, _ = self.captures[R19]
        # Give the additional movement check plausible timing around the
        # third blast. Real R19 positions still disprove the purported dodge.
        result = dict(native=native, bait=1056, retreat=1199, clear=1250, reentry=1355,
                      drop=1410, trapdoor={"hit": 1284})
        frames = {t: Frame(t, r["xyz"], tuple(r["held"]), r["yaw"]) for t, r in rows.items()}
        with self.assertRaisesRegex(RuntimeError, "did not clear"):
            bast.prove_dodge(result, clock, frames, set(), {1355})
        for change in (dict(p2_throw_reads=[]), dict(landings=native["landings"][:2])):
            with self.assertRaisesRegex(RuntimeError, "unique aimed barrel"):
                bast.prove_dodge(dict(result, native=dict(native, **change)), clock, frames, set(), {1355})

    def test_shifted_approach_and_escape_budget_without_a_drop(self):
        rows, _, native, _ = self.captures[R19]
        pilot = bast.Pilot(True, bast.REVISION)
        # Insert the extra neutral hold; reuse only pre-damage P2 movement.
        for t in range(1, 1111):
            r = rows[t if t <= 827 else max(827, t-40)]
            pilot.observe(r)
            frame = Frame(t, r["xyz"], tuple(r["held"]), r["yaw"])
            cmd = pilot.step(r["level"], frame, not r["scene"] and not r["gate"], r["pose"])
            self.assertEqual(list(cmd), r["sent"], t)
            if t == 1028:
                self.assertGreater(math.dist(frame.xyz[1], bast.PANEL), 9)
        self.assertEqual((pilot.reached["marker"], pilot.bait), (867, 1096))
        # Controller budget only: conservative north/south walk, no simulated
        # script, explosion, floor removal or success. Stay blocked on a lid.
        x, y, z = pilot.previous
        blast = native["landings"][2]
        for t in range(1111, 1500):
            y += {0: 0, 1: -.13, 2: .13}[cmd[1]]
            pos = (x, y, z-.24*(y-52.58))
            frame = Frame(t, (bast.HERO, pos, bast.GUEST, bast.GUEST), cmd, IDLE)
            cmd = pilot.step(bast.LEVEL, frame, True, IDLE)
            self.assertEqual(cmd, (0, cmd[1], 0, 0))
            if t == blast["throw"]:
                self.assertLess(math.dist(pos, bast.PANEL), .9)
            if blast["impact"] <= t <= 1336:
                self.assertGreater(math.dist(pos, bast.PANEL), 6)
                self.assertEqual(cmd, IDLE)
            if t == 1410:
                self.assertLess(math.dist(pos, bast.PANEL), 1)
            if pilot.stop:
                break
        self.assertTrue(blast["throw"] < pilot.retreat < pilot.clear < blast["impact"])
        self.assertTrue(blast["last"] < 1336 < pilot.reentry)
        self.assertEqual((pilot.stop, pilot.drop), ("blocked_trapdoor", None))


@unittest.skipUnless((SOURCE/"frames.jsonl").exists(), "R17 lake journal unavailable")
class Arrival(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.files = bast.source_files(SOURCE)
        cls.before = bast.hub.saved(SOURCE)
        cls.path = sorted(SOURCE.glob("*.trace"))[1]
        cls.visit, = parse_trace(cls.path.read_bytes())
        with (SOURCE/"frames.jsonl").open() as stream:
            cls.rows = {r["tick"]: r for r in map(json.loads, stream) if r["tick"] >= 3887}
        cls.clock = bast.hub.clocks([cls.path], 3887, max(cls.rows), 0,
                                    bast.hub.ONWARD._replace(level=bast.LEVEL))
        cls.native, cls.events = bast.scripts(cls.path, cls.visit, cls.clock)

    def test_wrong_source_or_incomplete_audit_copies_nothing(self):
        with tempfile.TemporaryDirectory() as work, patch.object(bast.lake, "audit") as audit:
            copy = Path(work)
            with self.assertRaisesRegex(RuntimeError, "original R17"):
                bast.stage(SOURCE.parent/"diagnostic-learn31-lake-cen0b547", copy)
            with self.assertRaisesRegex(RuntimeError, "Changed R17"):
                bast.stage(copy/SOURCE.name, copy)
            audit.assert_not_called()
            audit.return_value = {"complete": False}
            with self.assertRaisesRegex(RuntimeError, "Incomplete earned"):
                bast.stage(SOURCE, copy)
            audit.assert_called_once_with(SOURCE)
            self.assertEqual(list(copy.iterdir()), [])

    def test_real_native_entry_preparation_is_not_a_cp2_resume(self):
        game, entry, _, record = self.before
        self.assertEqual((game.level, game.previous, game.revision, game.entry, record),
                         (bast.MAP, "Learn_31", 7, (11, 1, 2), None))
        with tempfile.TemporaryDirectory() as work:
            copy = Path(work)
            # Use only the original bytes with the host's actual offline resume path.
            for name in self.files:
                (copy/name).write_bytes((SOURCE/name).read_bytes())
            save = copy/"campaign.json"
            box = copy/"scratch"
            box.mkdir()
            checkpoints = bast.cp.Checkpoints(box, bast.MAP, campaign_path=save, campaign_id=game.campaign_id)
            self.assertIsNone(checkpoints.request_resume(Progress.for_campaign(save, 7)))
            self.assertEqual((box/"checkpoint-state.entry").read_bytes(), entry)
            self.assertEqual(entry, (SOURCE/"checkpoint-state.exit").read_bytes())
            self.assertTrue(bast.cp.valid_entry(entry, bast.MAP, 3886))
            self.assertFalse(any((box/name).exists() for name in ("restore.txt", "checkpoint.txt")))
            self.assertEqual(bast.host.recovery_report(save)["selected"], "entry")
        first = dict(self.rows[3887], tick=1)
        bast.first_frame(first, entry)
        with self.assertRaisesRegex(RuntimeError, "World"):
            bast.first_frame(dict(first, cells=self.rows[4499]["cells"]), entry)
        with self.assertRaisesRegex(RuntimeError, "spawn"):
            bast.first_frame(dict(first, xyz=self.rows[4498]["xyz"]), entry)

    def test_actual_overlap_and_release_before_first_p2_request(self):
        pilot = bast.Pilot()
        for t in range(3887, 4543):
            r = self.rows[t]
            pilot.observe(r)
            f = Frame(t, r["xyz"], tuple(r["held"]), r["yaw"])
            command = pilot.step(r["level"], f, not r["scene"] and not r["gate"], r["pose"])
            self.assertEqual(command, IDLE if t < 4542 else (0, 4, 0, 0))
        writes = self.native["movie_writes"]
        self.assertEqual(bast.opening(self.visit, self.rows, self.clock, pilot.started, writes),
                         dict(entry_begin=9, scene_begin=243, entry_end=300, scene_end=612,
                              release=4498, key1094=613))
        with self.assertRaisesRegex(RuntimeError, "movie release"):
            bast.opening(self.visit, self.rows, self.clock, pilot.started-1, writes)
        changed = dict(self.rows)
        changed[4186] = dict(changed[4186], scene=0)
        with self.assertRaisesRegex(RuntimeError, "token"):
            bast.opening(self.visit, changed, self.clock, pilot.started, writes)
        with self.assertRaisesRegex(RuntimeError, "1094"):
            bast.opening(self.visit, self.rows, self.clock, pilot.started, [])
        changed = dict(self.rows)
        changed[4499] = dict(changed[4499], cells=changed[4498]["cells"])
        with self.assertRaisesRegex(RuntimeError, "1094"):
            bast.opening(self.visit, changed, self.clock, pilot.started, writes)

    def test_real_marker_presence_and_hero_zone_do_not_prove_a_guest_save(self):
        world, = SOURCE.glob("session-*.world.log")
        with world.open("rb") as stream:
            fields = next(line for line in stream if line.startswith(b"WORLD 4498 ")).split()[2:]
        self.assertEqual(bast.actors(fields), {44, 56, 110})
        with self.assertRaisesRegex(RuntimeError, "110"):
            bast.actors([v.replace(b"24.8267", b"25.8267") for v in fields])
        info, events = self.native, self.events
        self.assertEqual(info["edges"][110], [[2, 1, 2], [746, 2, 3]])
        self.assertEqual((info["door_checks"], info["panel_writes"]), ([], []))
        self.assertFalse((SOURCE/"final/checkpoint.txt").exists())
        with self.assertRaisesRegex(RuntimeError, "panel or door"):
            bast.trapdoor(dict(native=info, drop=None), events, self.clock, {}, set(), {})

    def test_real_p2_pulse_requires_both_support_and_timed_native_heading(self):
        frames = {t: Frame(t, r["xyz"], tuple(r["held"]), r["yaw"]) for t, r in self.rows.items()}
        with patch.object(bast.exit30, "SOURCE", bast.LEVEL):
            generation, support = bast.exit30.guest_ground(self.path, self.clock, frames, 4698, 4717)
        self.assertEqual(generation, 2)
        dry = bast.visit31.native_support(self.path, 2, 831)
        grounded = {t for t in support if self.clock[t] in dry}
        heads = bast.exit30.headings(self.path, bast.LEVEL, self.clock)
        axes = {t for t in heads if any(v[:3] == (2, 1, 2) for v in heads[t])}
        self.assertGreaterEqual(bast.travel(frames, axes, grounded, 4698, 4716, "pulse"), 5)
        for heading, floor in ((set(), grounded), (axes, set())):
            with self.assertRaisesRegex(RuntimeError, "driven supported"):
                bast.travel(frames, heading, floor, 4698, 4716, "pulse")


@unittest.skipUnless((ROOT/"patched/local.json").exists(), "No local PC configuration")
class Retail(unittest.TestCase):
    def test_linked_panel_trapdoor_and_pirate_operand(self):
        name = "Bast_20/Bast_20.sna"
        if not (levels()/name).exists():
            self.skipTest("PC level unavailable")
        data = read_level(levels(), name, {name: "a476a8818e6d6d049dd4b26df857283f03393ec5d3fcdd32110b24a2fb31a553"})
        word, ptr = cage_readers(data)

        def actor(std, uid, position):
            so = ptr(std+12)
            obj = ptr(so+4)
            self.assertEqual((ptr(obj+4), word(std+8)+1), (std, uid))
            self.assertLess(math.dist(struct.unpack_from("<3f", data, ptr(so+36)+4), position), .001)
            return ptr(ptr(obj+12))

        def rule(mind, state):
            return ptr(ptr(ptr(ptr(ptr(mind)))+12*(state-1)))

        marker = actor(0x1b98d, 110, bast.CHECKPOINT)
        panel = actor(0xebd9, 44, bast.PANEL)
        door = actor(0x1263d, 56, bast.DOOR)
        pirate = actor(0x117d5, 53, (52.23349, 32.09398, -44.28725))
        movie = actor(0x19dcd, 102, (22.2366, 76.1434, -60.749))
        fields = ptr(ptr(ptr(ptr(movie+12)))+4)
        for buffer in (4, 8):
            self.assertEqual(ptr(ptr(ptr(door+12)+buffer)), ptr(0xebd9+12))
            self.assertEqual(word(ptr(ptr(pirate+12)+buffer)+4), word(ptr(ptr(marker+12)+buffer)))
            self.assertEqual(word(ptr(ptr(movie+12)+buffer)+word(fields+49*16)), 1094)
        matches(data, 0x124de7, (4, 351), (2, 12), (23, 0x1b5ad8), (11, 42), (11, 49), (12, 1))
        matches(data, rule(marker, 2), (0, 0), (1, 10), (0, 11), (12, 1), (11, 0))
        matches(data, rule(panel, 2), (0, 3), (1, 66), (0, 8), (0, 0), (1, 0), (1, 9), (3, 207),
                (12, 0), (13, 0x40a00000), (1, 4), (3, 205), (12, 5), (0, 8),
                (4, 175), (12, 0x8004020), (12, 0x8000000))
        matches(data, rule(door, 2), (0, 3), (2, 24), (11, 0), (1, 75), (12, 28), (0, 8), (4, 69))
        throw = rule(pirate, 12)
        self.assertEqual(ptr(throw+23*8), 0x2005)
        matches(data, throw+41*8, (11, 0), (2, 12), (11, 1), (9, 0))
        pirate_fields = ptr(ptr(ptr(ptr(pirate+12)))+4)
        self.assertEqual(word(ptr(ptr(pirate+12)+4)+word(pirate_fields+9*16)), 50)

        # #15 I2 r3 CollideWithGround generates Flash at Position and
        # sets its d1. The radius is a contact test, not a broadcast.
        barrel = ptr(ptr(0x2005+12))
        ground = ptr(ptr(ptr(ptr(ptr(barrel)))+12)+8)
        self.assertEqual(ground, 0xf6bbb)
        matches(data, ground, (0, 0), (1, 27), (0, 8))
        matches(data, 0xf6c2b, (2, 11), (11, 2), (3, 66), (23, word(0xf6c43)), (9, 0))
        matches(data, 0xf6c93, (11, 2), (11, 1), (12, 1))
        flash = ptr(0xf6c43)
        self.assertEqual(flash, 0x115)
        for obj, radius in ((flash, 4.), (ptr(ptr(0xebd9+12)+4), 1.)):
            zones = ptr(ptr(obj+20)+4)
            shape = ptr(ptr(zones)+4)
            sphere = ptr(ptr(ptr(shape+20)))
            self.assertEqual((word(zones+8), word(shape+44)), (1, 0x10001))
            self.assertEqual(struct.unpack_from("<3f", data, ptr(shape)), (0., 0., 0.))
            self.assertEqual(struct.unpack_from("<f", data, sphere), (radius,))
        mind = ptr(ptr(flash+12))
        mem = ptr(mind+12)
        self.assertEqual(word(ptr(ptr(ptr(mem))+4)+2*16), 4)
        for buffer in (4, 8):
            self.assertEqual(word(ptr(mem+buffer)+4), 0x21515a0)
        self.assertEqual(rule(mind, 4), 0xf1b2b)
        # d5 = list[0]. Remove d2 (fixed Ray) only, re-read index zero;
        # the remaining recipient gets priority 100/type 5/real[0] 5.
        matches(data, 0xf1cd3, (4, 22), (11, 7), (12, 1), (17, 1),
                (0, 1), (1, 41), (11, 7), (0, 8), (2, 11), (11, 5), (3, 50), (11, 7), (12, 0),
                (0, 0), (1, 4), (11, 5), (11, 2), (0, 8), (4, 27), (11, 7), (12, 0),
                (0, 1), (1, 41), (11, 7), (0, 8), (2, 11), (11, 5), (3, 50), (11, 7), (12, 0),
                (0, 0), (1, 5), (11, 5), (11, 2), (0, 8))
        matches(data, 0xf1e73, (2, 24), (11, 5), (4, 232), (12, 100), (12, 5),
                (2, 24), (11, 5), (4, 233), (12, 100), (12, 0), (11, 6),
                (2, 24), (11, 5), (4, 234), (12, 100), (12, 0), (13, 0x40a00000))


if __name__ == "__main__":
    unittest.main()
