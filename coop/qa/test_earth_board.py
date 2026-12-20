"""Reduced reader vectors only. No sessions, evidence directories or saves."""
import asyncio
from pathlib import Path
import math
import tempfile
import unittest
from unittest.mock import AsyncMock, Mock, patch

from net.server import LiveSeats, Peer
from qa import earth_board as earth
from qa.earned_drop import intersections, triangles


def frame(pos, platform, rider, seq=0):
    return dict(STATE=[*map(str, earth.LEDGE), "1", *map(str, pos)],
                WORLD=["12", "12", "1", "0", "22,plate_forme,IVP_plateforme,206,0,0,"
                       + ",".join(map(str, platform))],
                PLATFORM=["1", f"22,18794,26841,0,-26841,18794,0,R{rider}"],
                LIFE=["0", "0"], MAXHP=["30", "30"], SCENE=["0"], EGATE=["0"],
                KEYS=["0"]*12, SAMPLES=(["1", str(seq), "2", str(seq)] if seq else ["0"]*4)+["0"]*4,
                HEADING=["1"], OWNERS=["1", "2", "0", "0"])


def entry_frame(pos, lift=0, seq=0):
    f = frame(pos, earth.STATION, 0, seq)
    f["WORLD"][2] = "2"
    f["WORLD"].append("50,matos_terre,SUN_Porte_Simpl,46,0,0,-15480.3,3383.76,"
                      + str(round(earth.DOOR[2]+lift, 2)))
    return f


class Course(unittest.TestCase):
    @unittest.skipUnless((earth.ROOT/"patched/local.json").is_file(), "Installed PC levels unavailable")
    def test_installed_route(self):
        retail = earth.retail
        earth.layout()
        data = retail.read_level(retail.levels(), earth.SNA, retail.DIGESTS)
        word, ptr = retail.cage_readers(data)
        faces = [f for ipo in (0x26954, 0x2980c, 0x281b4, 0x27480, 0x26b5c, 0x27174, 0x26d64, 0x27ca0)
                 for f in triangles(data, ptr, ipo) if f[2][2] > .75]
        self.assertEqual(word(ptr(ptr(0x47c8c)+12)) >> 16, 0x40)
        for x, y, elem in [(-15474.4, 3381.02, 0x3b528), (-15476.15, 3382.94, 0x3b528),
                           (-15480.55, 3383.25, 0x5716c), (earth.FAR_SIDE, 3383.45, 0x57078),
                           (-15486.4, 3384.15, 0x57078)]:
            hits = intersections(faces, (x, y, -7285), (x, y, -7287))
            self.assertIn(elem, [identity[0] for _, identity, _ in hits])
        floors = earth.layout()
        for point, expected in ((earth.LEDGE, "deck"), (earth.LANDING, "shelf"),
                                ((-15556.35, 3350.5, -7291.22), "ramp"),
                                ((-15554.3154, 3362.75684, -7294.29834), "strip"),
                                ((-15510.2646, 3405.16772, -7327.20068), "wall48_pit"),
                                ((-15556.35, 3363.5, -7292.89), "bank"),
                                ((-15480.25, 3383.35474, -7286.2085), "throat")):
            x, y, z = point
            self.assertEqual({name for _, name, _ in intersections(floors, (x, y, z+.15),
                                                                    (x, y, z-.15))}, {expected})
        for name, x, y, z in earth.COURSE:
            if name in ("wall", "traverse", "board"):
                continue
            with self.subTest(name=name):
                hits = list(intersections(faces, (x, y, z+1), (x, y, z-1)))
                self.assertTrue(hits)
                self.assertTrue(any(abs(point[2]-z) < .6 for _, _, point in hits))

    def test_strip_controls_keep_speed_and_wait_for_lip(self):
        gap = next(i for i, row in enumerate(earth.COURSE) if row[0] == "gap")
        old, p = earth.Pilot(earth.DECK), earth.Pilot()
        old.leg = p.leg = gap
        old.since = p.since = 1323
        request = frame((-15555.8721, 3349.08301, -7291.11426), earth.STATION, 0)
        self.assertEqual(old.command(2, 1414, request, 3300), (18, 1414, 16385))
        key, src, heading = p.command(2, 1414, request, 3300)
        self.assertEqual((key, src), (1, 1414))
        self.assertAlmostEqual((heading-1)*360/65536, 271.6, delta=.1)
        self.assertFalse(p.jumps)
        lip = frame((-15556.35, 3350.5, -7291.22), earth.STATION, 0)
        p.previous = (-15556.35, 3350.33, -7291.21)
        self.assertEqual(p.command(2, 1423, lip, 3300), (17, 1423, 49153))
        lip["KEYS"][1] = "17"
        self.assertEqual(p.step(1425, lip), 17)
        self.assertEqual(p.command(2, 1442, lip, 3300), (1, 1442, 49153))
        lip["KEYS"][1] = "1"
        self.assertEqual(p.step(1444, lip), 1)
        self.assertEqual(p.step(1462, lip), 1)
        self.assertEqual(p.command(2, 1463, lip, 3300), (17, 1463, 49153))
        p = earth.Pilot()
        p.leg, p.since = gap, 1323
        lip["STATE"][5] = "3351.2"
        self.assertEqual(p.step(1428, lip), 0)
        self.assertEqual(p.stop[1], "missed_strip_lip")

    @unittest.skipUnless((earth.ROOT/"patched/local.json").is_file(), "Installed PC levels unavailable")
    def test_strip_needs_first_landing_on_bank_and_applied_hover(self):
        p = earth.Pilot()
        p.jumps["bank"] = dict(down=10, up=29)
        ramp, bank = (-15556.35, 3350.5, -7291.22), (-15556.35, 3363.5, -7292.89)
        floors = earth.layout()
        frames = {t: frame(ramp, earth.STATION, 0) for t in range(1, 151)}
        steps = {t: (0, ramp) for t in frames}
        steps[10], steps[150] = (1, ramp), (1, bank)
        frames[49]["KEYS"][1] = "17"
        frames[49]["KEYS"][9] = str(21 << 16)
        report = {}
        earth.strip_crossing(p, frames, steps, floors, report)
        self.assertEqual(report["strip_crossing"]["landed"], 150)
        steps[140] = 1, (-15554.3154, 3362.75684, -7294.29834)
        with self.assertRaisesRegex(ValueError, "ramp-to-bank"):
            earth.strip_crossing(p, frames, steps, floors, report)
        steps[140] = 0, bank
        frames[49]["KEYS"][1] = "1"
        with self.assertRaisesRegex(ValueError, "hover"):
            earth.strip_crossing(p, frames, steps, floors, report)

    def test_echo_release_hover_and_stall(self):
        p = earth.Pilot(earth.RUNNER)
        f = frame(earth.COURSE[0][1:], earth.STATION, 0)
        self.assertEqual(p.step(195, f), 26)
        f["KEYS"][1] = "26"
        self.assertEqual(p.step(198, f), 26)
        self.assertEqual(p.step(215, f), 10)
        f["KEYS"][1] = "10"
        self.assertEqual(p.step(218, f), 10)
        self.assertEqual(p.step(235, f), 26)
        self.assertEqual(p.step(556, f), 0)
        self.assertEqual(p.stop[1], "blocked_shelf")

    def test_guest_moves_on_first_frame_bends_west_and_brakes(self):
        p = earth.Pilot(earth.RUNNER)
        f = entry_frame(earth.SPAWN)
        self.assertIsNone(earth.Pilot().command(1, 1, f, 3300))
        self.assertIsNone(earth.Pilot(earth.LEGACY).command(2, 1, f, 3300))
        key, src, axis = p.command(2, 1, f, 3300)
        self.assertEqual((key, src), (1, 1))
        self.assertAlmostEqual((axis-1)*360/65536, 298.3, delta=.2)
        turn = entry_frame((-15474.3, 3381.1, -7286.22), 3)
        self.assertGreater(p.command(2, 39, turn, 3300)[2], axis)
        gate = entry_frame((-15480.5, 3383.45, -7286.22), 2)
        self.assertEqual(p.command(2, 81, gate, 3300)[0], 1)
        brake = entry_frame((-15485.4, 3384.1, -7286.22))
        self.assertEqual(p.command(2, 115, brake, 3300)[0], 0)
        self.assertEqual(p.step(194, brake), 0)
        self.assertNotEqual(p.step(195, brake), 0)
        self.assertIsNone(p.stop)

    def test_closed_gate_stops_without_a_retry(self):
        p = earth.Pilot(earth.RUNNER)
        f = entry_frame((-15478.92, 3384.84, -7286.22))
        self.assertEqual(p.step(94, f), 0)
        self.assertEqual(p.stop[1], "missed_door_50")
        self.assertEqual(p.step(195, f), 0)

    def test_door_requires_height_ground_and_clearance(self):
        edges = [(2, 1, 2), (6, 2, 5), (66, 5, 6), (66, 6, 4), (94, 4, 2)]
        report = {"entry": {"door": edges}}
        p = earth.Pilot(earth.RUNNER)
        frames, steps = {}, {}
        for t in range(1, 196):
            pos = (max(-15486.4, -15472.3-.13*max(0, t-12)), 3383.8, -7286.22)
            f = frames[t] = entry_frame(pos, max(0, min((t-5)/12, (94-t)/6)))
            steps[t] = 1, pos
            p.step(t, f)
        earth.crossing(frames, steps, p, report)
        t = report["door_crossing"]["tick"]
        steps[t] = 0, steps[t][1]
        with self.assertRaisesRegex(ValueError, "grounded"):
            earth.crossing(frames, steps, p, report)
        steps[t] = 1, steps[t][1]
        frames[110] = entry_frame(earth.SPAWN)
        with self.assertRaisesRegex(ValueError, "far shelf"):
            earth.crossing(frames, steps, p, report)
        frames[66] = entry_frame(earth.SPAWN)
        with self.assertRaisesRegex(ValueError, "door lift"):
            earth.crossing(frames, steps, p, report)

    def test_wall_sign_and_unarmed_station(self):
        p = earth.Pilot()
        p.leg = 4
        wall = frame((-15523, 3390, -7285), earth.STATION, 0)
        wall["KEYS"][1] = "4"
        self.assertEqual(p.step(300, wall), 4)
        wall["STATE"][5] = "3391"
        self.assertEqual(p.step(314, wall), 8)
        p.leg = len(earth.COURSE)-1
        f = frame(earth.COURSE[-2][1:], (*earth.STATION[:2], -7300.17), 0)
        self.assertEqual(p.step(320, f), 0)
        f = frame(earth.COURSE[-2][1:], earth.STATION, 0)
        for t in range(321, 410):
            self.assertEqual(p.step(t, f), 0)
        self.assertEqual(p.step(410, f), 24)
        self.assertEqual(p.step(411, frame(earth.STATION, earth.STATION, 2)), 0)
        self.assertEqual(p.step(412, f), 0)

    def test_north_shelf_and_terminal_stop(self):
        p = earth.Pilot()
        lip = frame(earth.COURSE[0][1:], earth.STATION, 0)
        key, src, heading = p.command(2, 216, lip, 3300)
        self.assertEqual((key, src), (17, 216))
        self.assertAlmostEqual((heading-1)*360/65536, 309.25, delta=.2)
        lip["KEYS"][1] = "17"
        self.assertEqual(p.step(218, lip), 17)
        self.assertEqual(p.step(235, lip), 1)
        lip["KEYS"][1] = "1"
        self.assertEqual(p.step(237, lip), 1)
        self.assertEqual(p.step(255, lip), 17)
        land = frame(earth.LANDING, earth.STATION, 0)
        land["KEYS"][9] = str(143 << 16 | 1)
        land["WORLD"][1] = "9"
        self.assertEqual(p.step(320, land), 0)
        self.assertEqual(p.stop[1], "terminal_guest")
        self.assertEqual(p.step(330, lip), 0)

    def test_final_jump_needs_an_airborne_approach(self):
        pilot = earth.Pilot()
        pilot.contact = 370
        pilot.stop = (370, "contact", earth.STATION)
        pilot.jumps = {name: dict(request=298, down=300, up=318) for name in
                       ("shelf", "wall", "drop", "top", "bank", "board")}
        rim = earth.COURSE[-2][1:]
        steps = {t: (int(t == 300), rim) for t in range(300, 371)}
        frames = {t: frame(rim, earth.STATION, 0) for t in steps}
        with self.assertRaisesRegex(ValueError, "final jump"):
            earth.approach(pilot, frames, steps)
        frames[335]["STATE"][6] = str(rim[2]+4)
        earth.approach(pilot, frames, steps)
        steps[367] = (1, rim)
        with self.assertRaisesRegex(ValueError, "final jump"):
            earth.approach(pilot, frames, steps)


class Ride(unittest.TestCase):
    def setUp(self):
        self.frames, self.steps, self.calls = {}, {}, {}
        x, y, z = earth.STATION
        for t in range(1, 100):
            point = (x+max(0, t-30)*.08, y, z)
            guest = (point[0], y, z+.9+max(0, 29-t)*.07)
            self.frames[t] = frame(guest, point, 2 if t >= 29 else 0)
            self.steps[t] = (25 if t >= 30 else 0), guest
            if t >= 30 and t % 2 == 0:
                self.calls[t] = [(1, earth.SPEED, -1), (2, earth.SON, 1)]
                if t % 8 == 4:
                    self.calls[t].append((3, earth.LOCK, -1))
        self.calls[30][:0] = [(1, earth.SON, 1), (1, "eProc_SendMusicRequest", -1),
                              (1, earth.FIX, -1), (1, "eProc_ChangeOneCustomBit", -1),
                              (1, "eProc_SetBrainComputeFrequency", -1),
                              (1, "eProc_ChangeMyComport", -1)]

    def check(self):
        return earth.journey(self.frames, self.steps, 30, self.calls)

    def test_neutral_translation_excludes_placement(self):
        self.assertAlmostEqual(self.check()["displacement"], .08*54)
        for t in range(30, 100):
            self.frames[t] = self.frames[29]
        with self.assertRaisesRegex(ValueError, "independent"):
            self.check()

    def test_missing_vacancy_guest_only_and_half_links(self):
        for t, tag in ((18, None), (29, "R1"), (55, "R3"), (67, "R0"), (98, None)):
            prev = self.frames[t].pop("PLATFORM")
            if tag:
                self.frames[t]["PLATFORM"] = ["1", prev[1][:-2]+tag]
            with self.subTest(t=t), self.assertRaises(ValueError):
                self.check()
            self.frames[t]["PLATFORM"] = prev
        for flags in (1, 8, 16):
            self.steps[64] = flags, self.steps[64][1]
            with self.assertRaisesRegex(ValueError, "parent"):
                self.check()

    def test_guest_motion_and_other_uid_are_not_platform_motion(self):
        for t in range(30, 100):
            f = self.frames[t]
            f["WORLD"][2] = "2"
            f["WORLD"].append("23"+f["WORLD"][4][2:])
            f["WORLD"][4] = self.frames[29]["WORLD"][4]
        with self.assertRaisesRegex(ValueError, "not riding"):
            self.check()

    def test_controller_evidence_and_neutral_control_required(self):
        for t in (30, 36):
            for index in (0, 1):
                event = self.calls[t].pop(index)
                with self.subTest(event=event), self.assertRaises(ValueError):
                    self.check()
                self.calls[t].insert(index, event)
        self.frames[65]["KEYS"][1] = "8"
        with self.assertRaisesRegex(ValueError, "Driven"):
            self.check()

    def test_native_brain_clock_and_if4(self):
        self.calls[37] = self.calls[36]
        with self.assertRaisesRegex(ValueError, "cadence"):
            self.check()
        del self.calls[37]
        self.calls[52].pop()
        with self.assertRaisesRegex(ValueError, "If4"):
            self.check()

    def test_native_placement_must_target_guest(self):
        self.steps[30] = 24, earth.LEDGE
        with self.assertRaisesRegex(ValueError, "placement not applied"):
            self.check()


class OnwardPilot(unittest.TestCase):
    def test_v7_keeps_yaw_gate_and_waits_for_observed_alignment(self):
        self.assertEqual(earth.plan(6600, "0"*64, earth.TURN)["pilot"], "earth-ivp-7")
        old = earth.Pilot(earth.WALL)
        guest, host, late, far = (earth.Pilot(earth.TURN) for _ in range(4))
        for p in (old, guest, host, late, far):
            p.contact = 2068

        def riding(y, yaw, pos):
            f = frame(pos, (-15509.8, y, -7324.72), 2)
            f["WORLD"][2] = "2"
            f["WORLD"].append("48,matos_terre,OLD_mur_a_eclat,14,0,0,-15513,3407.65,-7323.02")
            f["KEYS"][5] = str(yaw)
            return f

        start = riding(3396.26, 48442, (-15510.2109, 3396.37622, -7323.68115))
        before = riding(3397.89, 38157, (-15510.0859, 3398.00854, -7323.94287))
        aligned = riding(3397.97, 37862, (-15510.0781, 3398.08984, -7323.95557))
        for p in (old, guest, host, late, far):
            self.assertEqual(p.step(4710, start), 1)
        self.assertEqual(old.step(4730, before), 0)
        self.assertEqual(old.stop[:2], (4730, "missed_wall_aim"))
        self.assertEqual(guest.step(4730, before), 1)
        self.assertIsNone(guest.volley)
        self.assertEqual(guest.command(2, 4731, aligned, 6600), (32, 4731, earth.HEADING))
        self.assertEqual(host.command(1, 4731, aligned, 6600), (0, 4731, 0))
        for t in range(4732, 4815):
            self.assertEqual(guest.step(t, aligned), 32 if any(s <= t < s+9 for s in (4731, 4767, 4803)) else 0)
        self.assertEqual(late.step(4738, aligned), 0)
        self.assertEqual(far.step(4732, riding(3398.5, 37862, earth.player(aligned, 2))), 0)
        for p in (late, far):
            self.assertEqual(p.stop[1], "missed_wall_aim")
            self.assertIsNone(p.volley)

    def test_wall_control_is_guest_only_bounded_and_yaw_gated(self):
        self.assertEqual(earth.plan(6600, "0"*64, earth.WALL)["pilot"], "earth-ivp-6")
        f = frame((-15510.2, 3396.5, -7323.7), (-15510, 3396.4, -7324.5), 2)
        f["WORLD"][2] = "2"
        f["WORLD"].append("48,matos_terre,OLD_mur_a_eclat,14,0,0,-15513,3407.65,-7323.02")
        f["KEYS"][5] = "55106"
        guest, host, old, stuck = (earth.Pilot(v) for v in (earth.WALL, earth.WALL, earth.ONWARD, earth.WALL))
        for p in (guest, host, old, stuck):
            p.contact = 2028
        self.assertEqual(guest.command(2, 4670, f, 6600)[:2], (1, 4670))
        self.assertEqual(stuck.step(4670, f), 1)
        self.assertEqual(stuck.step(4690, f), 0)
        self.assertEqual(stuck.stop[1], "missed_wall_aim")
        f["KEYS"][5] = "35318"
        for t in range(4682, 4810):
            self.assertEqual(old.step(t, f), 0)
            self.assertEqual(guest.step(t, f), 32 if any(s <= t < s+9 for s in (4682, 4718, 4754)) else 0)
            cmd = host.command(1, t, f, 6600)
            if cmd:
                self.assertEqual(cmd, (0, t, 0))
        f["PLATFORM"][1] = f["PLATFORM"][1][:-1]+"0"
        self.assertEqual(guest.step(4810, f), 0)
        self.assertEqual(guest.stop[1], "lost_ride")
        self.assertNotIn("exit", guest.jumps)

    def test_wall_retirement_needs_native_branch_and_leased_projectile(self):
        p = earth.Pilot(earth.WALL)
        p.turn, p.volley = 500, 510
        pos = (-15510.2, 3396.5, -7323.7)
        frames, steps = {}, {}
        for t in range(1, 701):
            f = frames[t] = frame(pos, (-15510, 3396.4, -7324.5), 2)
            steps[t] = 25, pos
            if t < 602:
                f["WORLD"][2] = "2"
                f["WORLD"].append("48,matos_terre,OLD_mur_a_eclat,14,0,0,-15513,3407.65,-7323.02")
            if t in range(502, 512):
                f["KEYS"][1] = "1"
            if any(s <= t < s+9 for s in (512, 548, 584)):
                f["KEYS"][1] = "32"
        events = {602: [(1, "eCond_HitByCollider", 1), (1, "eFunc_GetColliderType", -1),
                        (1, "eCond_Equal", 1), (1, "eProc_KillPerso", -1)]}
        shots = ["SHOT Earth_20 590 ALLOC 3 6 0 2 2 1 projectiles Alw_Projectile_".split(),
                 "SHOT Earth_20 600 RELEASE 3 6 0 2 2 1 _ _".split()]

        def check():
            return earth.wall_pass(p, frames, steps, events, shots, 200)

        self.assertEqual(check()["retired"], 602)
        p.turn = 489
        with self.assertRaisesRegex(ValueError, "bounded"):
            check()
        p.revision = earth.TURN
        self.assertEqual(check()["retired"], 602)
        p.turn = 482
        with self.assertRaisesRegex(ValueError, "bounded"):
            check()
        p.revision, p.turn = earth.WALL, 500
        for row, i, bad in ((shots[0], 5, "7"), (shots[0], 7, "1"), (shots[1], 8, "3"),
                            (shots[1], 2, "597"), (shots[0], 2, "501"), (shots[0], 10, "other"),
                            (events[602], 2, (1, "eCond_Equal", 0)), (events[602], 3, (1, earth.LOCK, -1)),
                            (frames[530]["KEYS"], 1, "17"), (frames[550]["KEYS"], 0, "32"),
                            (steps, 584, (1, pos))):
            old, row[i] = row[i], bad
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                check()
            row[i] = old
        frames[620] = frames[510]
        with self.assertRaisesRegex(ValueError, "break"):
            check()

    def test_explicit_revision_and_bounded_ride(self):
        self.assertEqual(earth.plan(3300, "0"*64)["pilot"], "earth-ivp-4")
        self.assertEqual(earth.plan(6600, "0"*64, earth.ONWARD)["pilot"], "earth-ivp-5")
        for revision, ticks in ((earth.ONWARD, 3300), (earth.REVISION, 6600)):
            with self.assertRaises(ValueError):
                earth.plan(ticks, "0"*64, revision)
        p, old = earth.Pilot(earth.ONWARD), earth.Pilot()
        p.leg = old.leg = len(earth.COURSE)-1
        board = frame((-15605.22, 3383.49, -7297.65), earth.STATION, 2)
        for t in range(2035, 2121):
            self.assertEqual(p.step(t, board), 0)
            self.assertEqual(old.step(t, board), 0)
        self.assertEqual(old.stop[:2], (2035, "contact"))
        self.assertIsNone(p.stop)
        self.assertEqual(p.command(2, 2121, board, 6600), (0, 2121, 16385))
        board["PLATFORM"][1] = board["PLATFORM"][1][:-1]+"0"
        self.assertEqual(p.step(2122, board), 0)
        self.assertEqual(p.stop[1], "lost_ride")

    def test_position_trigger_one_jump_then_release(self):
        p = earth.Pilot(earth.ONWARD)
        p.contact = 2035
        def riding(y, mask=2):
            return frame((-15511.8, y, -7330.4), (-15511.8, y, -7331.25), mask)
        self.assertEqual(p.step(5220, riding(3437.45)), 0)
        key, src, heading = p.command(2, 5221, riding(3437.53), 6600)
        self.assertEqual((key, src), (17, 5221))
        self.assertTrue(295 < (heading-1)*360/65536 < 310)
        launch = riding(3437.62, 0)
        launch["KEYS"][1] = "17"
        self.assertEqual(p.step(5222, launch), 17)
        self.assertEqual(p.step(5239, launch), 1)
        launch["KEYS"][1] = "1"
        self.assertEqual(p.step(5240, launch), 1)
        self.assertEqual(p.step(5262, launch), 1)
        self.assertEqual(p.step(5263, riding(3441)), 0)
        self.assertEqual(p.stop[1], "failed_release")


@unittest.skipUnless((earth.ROOT/"patched/local.json").is_file(), "Installed PC levels unavailable")
class OnwardProof(unittest.TestCase):
    """In-memory vectors only. No relay, capture or writable evidence."""
    @classmethod
    def setUpClass(cls):
        cls.floors = earth.layout()
        cls.path = earth.track(earth.read_level(earth.retail.levels(), earth.SNA, earth.retail.DIGESTS))

    def setUp(self):
        self.frames, self.steps, self.calls = {}, {}, {}
        self.dispatch = 200
        self.edges = [(1, 1, 7), (1, 7, 5), (86, 5, 6), (200, 6, 2)]
        for t in range(1, 200):
            self.frames[t] = frame(earth.STATION, earth.STATION, 0)
        t = self.dispatch
        points = self.path[:-1]+[(-15511.8, 3437.55, -7331.25)]
        for a, b in zip(points, points[1:]):
            count = 2*math.ceil(math.dist(a, b)*6)
            for i in range(count):
                q = tuple(u+(v-u)*i/count for u, v in zip(a, b))
                foot = (*q[:2], q[2]+.8)
                self.frames[t] = frame(foot, q, 2)
                self.steps[t] = 25, foot
                if t%2 == 0:
                    ops = self.calls[t] = []
                    if not i:
                        ops.extend([(1, "eCond_CollisionWP", 1), (1, "eFunc_ReseauIncrementIndex", -1)])
                    ops.extend([(1, earth.SPEED, -1), (2, earth.SON, 1)])
                    if t%8 == 0:
                        ops.append((3, earth.LOCK, -1))
                t += 1
        self.calls[200][:0] = earth.BOARD
        q = points[-1]
        start = (*q[:2], q[2]+.8)
        self.frames[t] = frame(start, q, 2)
        self.steps[t] = 25, start
        self.calls[t] = [(1, earth.SPEED, -1), (2, earth.SON, 1)]
        if t%8 == 0:
            self.calls[t].append((3, earth.LOCK, -1))
        self.free = t+1
        self.edges.append((t+2, 2, 8))
        self.calls[t+2] = [(2, earth.SON, 0), (2, "eProc_ChangeMyComport", -1)]
        self.pilot = earth.Pilot(earth.ONWARD)
        self.pilot.jumps["exit"] = dict(request=t, down=t+1, up=t+19, free=t+1)
        self.pilot.stop = (t+97, "observe_floor", earth.EXIT_FOOT)
        prev = start
        for i in range(1, 182):
            r = min(1, i/80)
            x, y, z = (u+(v-u)*r for u, v in zip(start, earth.EXIT_FOOT))
            foot = x, y, z+18*r*(1-r)
            self.frames[t+i] = frame(foot, q, 0)
            self.frames[t+i]["KEYS"][1] = "17" if i <= 18 else "1" if i <= 56 else "0"
            self.steps[t+i] = (25 if i == 1 else int(i > 80)), prev
            prev = foot

    def check(self):
        return earth.dismount(self.pilot, self.frames, self.steps, self.floors, self.dispatch)

    def turns(self):
        return earth.onward_turns(self.frames, self.calls, self.edges, self.dispatch, self.free, self.path)

    def test_only_first_real_static_ground_counts(self):
        self.assertEqual(self.check()["grounded"], self.free+80)
        for t, flags in ((self.free-5, 8), (self.free, 1), (self.free+4, 16),
                         (self.free+25, 1), (self.free+100, 25)):
            old = self.steps[t]
            self.steps[t] = flags, old[1]
            with self.subTest(t=t), self.assertRaises(ValueError):
                self.check()
            self.steps[t] = old
        self.frames[self.free+120]["STATE"][6] = str(earth.EXIT_FOOT[2]+.4)
        with self.assertRaises(ValueError):
            self.check()

    def test_parked_host_neutral_passenger_and_no_reboard(self):
        self.check()
        for t, tag, i, replacement in ((500, "STATE", 0, "-15488.5"), (500, "KEYS", 1, "1"),
                                       (self.free+10, "WORLD", 1, "9"), (self.free+180, "KEYS", 1, "1"),
                                       (self.free+110, "PLATFORM", 1, "22,1,2,3,4,5,6,R2")):
            row = self.frames[t][tag]
            old, row[i] = row[i], replacement
            with self.subTest(t=t), self.assertRaises(ValueError):
                self.check()
            row[i] = old

    def test_native_chain_and_drop_are_indispensable(self):
        hits = self.turns()["waypoints"]
        self.assertEqual(len(hits), 13)
        for t in (hits[4], 512, self.free+1):
            old = self.calls.pop(t)
            with self.subTest(t=t), self.assertRaises((ValueError, KeyError)):
                self.turns()
            self.calls[t] = old
        self.calls[self.free+3] = [(3, earth.LOCK, -1)]
        with self.assertRaisesRegex(ValueError, "recenter"):
            self.turns()
        self.calls.pop(self.free+3)
        self.edges.pop()
        with self.assertRaisesRegex(ValueError, "drop"):
            self.turns()

    def test_only_clocked_i9_pause_near_48(self):
        enter = min(range(200, self.free, 2), key=lambda t: math.dist(
            earth.xyz(earth.entity(self.frames[t], 22)), earth.PAUSE_AT))
        resume = enter+8
        self.edges[4:4] = [(enter, 2, 9), (resume, 9, 2)]
        change = (1, "eProc_ChangeMyComport", -1)
        self.calls[enter] = [(1, "eCond_Lesser", 1), change]
        for t in range(enter+2, resume, 2):
            self.calls[t] = [(1, "eCond_Greater", 0)]
        self.calls[resume][:0] = [(1, "eCond_Greater", 1), change]
        self.assertEqual(self.turns()["pause"], (enter, resume))
        del self.calls[enter+2]
        with self.assertRaisesRegex(ValueError, "timer"):
            self.turns()
        self.edges.pop(5)
        with self.assertRaisesRegex(ValueError, "I9 return"):
            self.turns()
        self.edges[5:5] = [(resume, 9, 3), (resume+32, 3, 7), (resume+34, 7, 5)]
        with self.assertRaisesRegex(ValueError, "I9 return"):
            self.turns()


class Feed(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        logs = {"relay.input.log": [], "native.input.log": [], "test.world.log": []}
        for s in (1, 2):
            logs[f"p{s}.log"] = [f"ID {s}", "INPUTT 1 0 0", "TIMED 1", "ROSTER 3",
                                 "NAME 1 Player 1", "NAME 2 Player 2", "GENERATIONS 1 2 0 0",
                                 "HEADING 1", "LEVEL 1 Earth_20"]
            logs["relay.input.log"].extend([f"RECV 0 {s} {s} 1 0 0 0 STALE",
                                            f"COMMIT 0 {s} {s} 1 0 0 0 STALE"])
        for t in range(1, 7):
            seq = 2 if t > 3 else 0
            f = entry_frame(earth.SPAWN, seq=seq)
            f["STATE"][:3] = map(str, earth.SPAWN)
            if t > 1:
                f["KEYS"][1] = "1"
                f["SAMPLES"][2:4] = ["2", "3" if seq else "2"]
            for name in ("LIFE", "SCENE", "MAXHP", "OWNERS", "HEADING", "SAMPLES",
                         "KEYS", "EGATE", "STATE", "PLATFORM", "WORLD"):
                logs["test.world.log"].append(f"{name} {t} "+" ".join(f[name]))
            for s in (1, 2):
                log = logs[f"p{s}.log"]
                for kind in ("LIFE", "MAXHP", "SCENE", "EGATE", "KEYS", "ACTIVE",
                             "SAMPLE", "STATE", "PLATFORM", "WORLD"):
                    values = {"ACTIVE": ["3"], "SAMPLE": [f["SAMPLES"][2*s-1]]}.get(kind, f.get(kind))
                    log.append(f"{kind} {t} "+" ".join(values))
                if t == 3 or (t == 1 and s == 2):
                    n = 2 if t == 1 else s+1
                    log.append(f"INPUTT {n} {s-1} {t}"+(" 54311" if s == 2 else ""))
                    logs["relay.input.log"].extend([f"RECV {2*t+1} {s} {s} {n} {s-1} {t} {t} OK",
                                                    f"COMMIT {2*t+1} {s} {s} {n} {s-1} {t} {s} OK"])
                poll = int(f["SAMPLES"][2*s-1])
                if poll:
                    logs["native.input.log"].append(f"POLL {2*t} {s} {poll} {s} {s-1} 0 OK 0")
            logs["native.input.log"].append(f"FRAME {2*t} {t}")
        for name, lines in logs.items():
            (self.folder/name).write_text("\n".join(lines)+"\n")

    def check(self):
        frames = earth.timeline(self.folder/"test.world.log")
        earth.party(frames, earth.RUNNER)
        pilot = earth.sockets(self.folder, frames, 8, earth.RUNNER)
        self.assertEqual(pilot.ack_axes[2], 54311)

    def mutate(self, name, old, new):
        path = self.folder/name
        text = path.read_text()
        self.assertIn(old, text)
        path.write_text(text.replace(old, new, 1))
        with self.assertRaises((ValueError, KeyError)):
            self.check()
        path.write_text(text)

    def test_pairing_on_both_sockets(self):
        self.check()
        for seat in (1, 2):
            self.mutate(f"p{seat}.log", ",R0", ",R2")
            self.mutate(f"p{seat}.log", "PLATFORM 3 ", "PLATFORM 4 ")
            self.mutate(f"p{seat}.log", "-15605.682", "-15505.682")
            self.mutate(f"p{seat}.log", f"SAMPLE 5 {seat+1}", "SAMPLE 5 1")
        self.mutate("test.world.log", ",R0", "")
        self.mutate("test.world.log", "26841,0,-26841", "0,0,-26841")
        self.mutate("test.world.log", "206,0,0", "202,0,0")

    def test_command_and_native_delivery(self):
        self.mutate("native.input.log", "FRAME 2 1\n", "")
        self.check()
        self.mutate("p2.log", "1 1 54311", "1 1 16385")
        self.mutate("relay.input.log", "RECV 7 2 2", "RECV 7 2 1")
        self.mutate("relay.input.log", "COMMIT 7 2 2 3 1 3 2 OK\n", "")
        self.mutate("native.input.log", "POLL 10 2 3 2 1 0", "POLL 10 2 3 2 1 15")
        self.mutate("native.input.log", "POLL 10 1 2 1", "POLL 10 1 2 2")
        self.mutate("native.input.log", "POLL 8 1", "POLL 4 1")
        self.mutate("test.world.log", "STATE 1", "STATE 2")

    def test_expiry_only_after_final_neutral_poll(self):
        path = self.folder/"relay.input.log"
        line = "COMMIT 348379300 1 1 0 0 6 0 EXPIRED\n"
        path.write_text(path.read_text()+line)
        self.check()
        for bad in (line.replace("6 0", "5 0"), line.replace("348379300", "330000000"),
                    line.replace("EXPIRED", "CLOSED"), line.replace("0 0 6", "0 1 6"), line+line):
            self.mutate("relay.input.log", line, bad)
        self.mutate("native.input.log", "FRAME 12 6", "FRAME 350000000 6")


class Readiness(unittest.TestCase):
    def test_subscriber_is_not_an_actor_until_first_input(self):
        # Exercise the relay protocol in memory, without a listener or host.
        peers, seats = {}, LiveSeats(2)
        for seat in (1, 2):
            peer = Peer(peers, seats)
            peer.link = Mock()
            peer.link.is_closing.return_value = False
            peer.link.get_write_buffer_size.return_value = 0
            peer.admit()
            peer.data_received(earth.SUBSCRIBE)
            if seat == 1:
                peer.data_received(b"INPUTT 1 0 0\n")
        self.assertEqual(seats.snapshot().ready, 1)
        self.assertEqual(seats.identities[:2], [1, 2])
        peer.send(b"OWNERS", 174, b"OWNERS 174 1 0 0 0\n")
        peer.link.write.assert_called_with(b"ACTIVE 174 1\n")
        peer.send(b"STATE", 174, b"STATE 174 1 2 3 1 1 2 3\n")
        peer.send(b"WORLD", 174, b"WORLD 174 12 -1 0 0\n")
        self.assertFalse(peer.current_frame(174))
        peer.data_received(b"INPUTT 1 0 0\n")
        self.assertEqual(seats.snapshot().ready, 3)
        self.assertEqual((peer.seq, peer.mask, peer.sample_tick), (1, 0, 0))
        peer.send(b"OWNERS", 175, b"OWNERS 175 1 2 0 0\n")
        peer.link.write.assert_called_with(b"ACTIVE 175 3\n")
        peer.send(b"STATE", 175, b"STATE 175 1 2 3 1 1 2 3\n")
        peer.send(b"WORLD", 175, b"WORLD 175 12 12 0 0\n")
        self.assertTrue(peer.current_frame(175))


class DeckJoin(unittest.TestCase):
    """Reduced subscribed prefix, activation and the first applied lip command."""
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.trace = self.folder/"test.trace"
        self.journals()

    def journals(self, late_boot=False):
        self.frames = {}
        pair = ["ROSTER 3", "NAME 1 Player 1", "NAME 2 Player 2"]
        end = ["HEADING 1", "LEVEL 1 Earth_20"]
        two = "GENERATIONS 1 2 0 0"
        feeds = {1: ["ID 1", "INPUTT 1 0 0", "TIMED 1", "ROSTER 1", "NAME 1 Player 1",
                     "GENERATIONS 1 0 0 0", *end],
                 2: ["ID 2", "TIMED 1", *pair, two, *end]}
        relay = ["RECV 0 1 1 1 0 0 0 STALE", "COMMIT 0 1 1 1 0 0 0 STALE"]
        native, move, axes = [], [], []
        seq = {1: 1, 2: 0}
        if late_boot:
            feeds[1].insert(-1, "INPUTT 2 0 0")
            relay.extend(["RECV 2 1 1 2 0 1 0 STALE", "COMMIT 3 1 1 2 0 1 0 STALE"])
            seq[1] = 2
        for t in range(1, 201):
            if t == 26:
                feeds[1].extend([two, *pair])
            # Only P1 exists during the entry. Advance its template to the deck.
            host = tuple(a+(b-a)*min(1, (t-1)/duration)
                         for a, b, duration in zip(earth.SPAWN, earth.LEDGE, (125, 70, 12)))
            f = self.frames[t] = entry_frame(host, max(0, min((t-5)/12, (94-t)/6)))
            f["STATE"][:3] = map(str, host)
            f["KEYS"][1] = str(int(t > 195))
            if t < 176:
                f["OWNERS"] = ["1", "0", "0", "0"]
                f["MAXHP"][1] = "0"
                f["WORLD"][1] = "-1"
            if t == 169:
                f["WORLD"][2] = "3"
                f["WORLD"].append("84,GenCheckpoint,CHR_CheckP,14,0,0,-15488.6,3384.3,-7286.1")
            for s in (1, 2):
                if s == 2 and t < 26:
                    continue
                key = int(s == 2 and t > 195)
                if s == 1 and t <= 3:
                    if t > 1:
                        native.append(f"POLL {t*2} 1 {seq[s]} 0 0 {t-2} OK 0")
                elif seq[s] > 1:
                    f["SAMPLES"][2*s-2:2*s] = [str(s), str(seq[s])]
                    native.append(f"POLL {t*2} {s} {seq[s]} {s} {key} {(t-1)%3} OK 0")
                elif t in (176, 177):
                    native.append(f"POLL {2*t} 2 1 0 0 {t-176} OK 0")
                for kind in earth.FEED:
                    values = {"ACTIVE": ["1" if t < 176 else "3"],
                              "SAMPLE": [f["SAMPLES"][2*s-1]]}.get(kind, f.get(kind))
                    feeds[s].append(f"{kind} {t} "+" ".join(values))
                if t%3 or s == 2 and t < 174:
                    continue
                seq[s] += 1
                src = 0 if s == 2 and t == 174 else t
                mask = int(s == 2 and t >= 195)
                axis = (" 53600" if mask else " 16385") if s == 2 and src else ""
                feeds[s].append(f"INPUTT {seq[s]} {mask} {src}{axis}")
                status = "OK" if src else "STALE"
                prefix = f"{2*t+1} {s} {s} {seq[s]} {mask} {t}"
                relay.extend([f"RECV {prefix} {src} {status}", f"COMMIT {prefix} {s if src else 0} {status}"])
            if not late_boot or t > 1:
                native.append(f"FRAME {2*t} {t}")
            if t >= 176:
                key = f["KEYS"][1]
                move.append(f"MOVE1 {t} 2 2 Earth_20 {key} 29439 {key} 767 1 1 -15488.89 3384.25 -7286.25")
                if key == "1":
                    axes.append(f"HEADING1 {t} 2 2 Earth_20 1 2 {f['SAMPLES'][3]} 53600 .414 -.910")
        life = ["LIFE 60 0 0 0 0 0", "LIFE 120 0 0 0 0 0",
                "MARKER_SAVE Earth_20 169 84 1 1 0 -15488.5986 3384.29712 -7286.10498 -15488.89 3384.25 -7286.25",
                "JOINPLACE 176 2 2 CURRENT -15488.89 3384.25 -7286.25", "LIFE 180 0 0 3 3 0"]
        for name, lines in {"p1": feeds[1], "p2": feeds[2], "native.input": native, "relay.input": relay,
                            "test.life": life, "test.movement": move, "test.heading": axes}.items():
            (self.folder/(name+".log")).write_text("\n".join(lines)+"\n")

    def check(self):
        earth.party(self.frames)
        pilot = earth.sockets(self.folder, self.frames, 3300)
        report = {"entry": {"end": 158, "door": [(2, 1, 2), (6, 2, 5), (66, 5, 6), (66, 6, 4), (94, 4, 2)]}}
        earth.guest_steps(self.trace, self.frames, 201, pilot, report)
        self.assertEqual(report["deck_join"]["first_step"], 176)
        self.assertEqual(report["native"]["moves"], 25)
        self.assertEqual(pilot.subscribed, 26)

    def early_guest(self):
        # Admission is visible to P1 before tick 25, but P2's CLAIM can
        # buffer the legacy view before its subscription reaches Peer.
        p1, p2 = self.folder/"p1.log", self.folder/"p2.log"
        lines = p1.read_text().splitlines()
        start = lines.index("GENERATIONS 1 2 0 0")
        at = lines.index("LIFE 25 0 0")
        p1.write_text("\n".join(lines[:at]+lines[start:start+4]+lines[at:start]+lines[start+4:])+"\n")
        peers, seats = {}, LiveSeats(2)
        for seat in (1, 2):
            peer = Peer(peers, seats)
            peer.link = Mock()
            peer.link.is_closing.return_value = False
            peer.link.get_write_buffer_size.return_value = 0
            peer.admit()
            if seat == 1:
                peer.data_received(earth.SUBSCRIBE+b"INPUTT 1 0 0\n")
        peer.link.write.reset_mock()
        for kind in ("LIFE", "MAXHP", "OWNERS", "SAMPLES", "KEYS", "STATE", "PLATFORM", "WORLD"):
            line = f"{kind} 25 "+" ".join(self.frames[25][kind])+"\n"
            peer.send(kind.encode(), 25, line.encode())
        self.assertFalse(peer.current_frame(25))
        peer.data_received(earth.SUBSCRIBE)
        wire = b"".join(call.args[0] for call in peer.link.write.call_args_list)
        tail = p2.read_bytes().split(b"LEVEL 1 Earth_20", 1)[1].lstrip(b"\r\n")
        p2.write_bytes(b"ID 2\nLEVEL 1 Earth_20\n"+wire+tail)
        return p2

    def test_v6_claim_buffer_is_raw_only_then_full_feed(self):
        normal = self.folder/"p2.log"
        commands = [s for s in normal.read_bytes().splitlines() if s.startswith(b"INPUTT")]
        self.assertEqual(earth.sockets(self.folder, self.frames, 6600, earth.WALL).subscribed, 26)
        raw = self.early_guest().read_bytes()
        ticks = []
        original = earth.Pilot.command

        def watch(pilot, seat, t, f, budget):
            if seat == 2:
                ticks.append(t)
            return original(pilot, seat, t, f, budget)

        with patch.object(earth.Pilot, "command", watch):
            report = {}
            pilot = earth.sockets(self.folder, self.frames, 6600, earth.WALL, report)
            self.assertEqual(report["p2_baseline"], dict(tick=25, first_full=26))
            self.assertEqual((pilot.subscribed, pilot.join), (26, 176))
            self.assertEqual(ticks, list(range(26, 201)))
            ticks.clear()
            live = self.folder/"stream"
            live.mkdir()
            peer = Mock(slot=2, seq=0)
            peer.writer.drain = AsyncMock()
            incoming = [s+b"\n" for s in raw.splitlines()[1:] if not s.startswith(b"INPUTT")]
            peer._line = AsyncMock(side_effect=incoming+[b""])
            asyncio.run(earth.stream(peer, live, live, 6600, None, earth.WALL))
            self.assertEqual(ticks, list(range(26, 201)))
            self.assertEqual((live/"p2.log").read_bytes().splitlines(), raw.splitlines())
            sent = [call.args[0] for call in peer.writer.write.call_args_list]
            self.assertEqual(sent, [earth.SUBSCRIBE, *(s+b"\n" for s in commands)])
            self.assertEqual(commands[0], b"INPUTT 1 0 0")

    def test_v6_stream_rejects_misordered_or_repeated_prefix(self):
        lines = self.early_guest().read_bytes().splitlines(True)[1:]
        level, state, world = lines[:3]
        start = next(i for i, line in enumerate(lines) if line.startswith(b"LIFE 26 "))
        for i, bad in enumerate(([level, world, state], [level, state, world, state, world],
                                 [b"TIMED 1\n", level, state, world],
                                 [level, state, world.replace(b"WORLD 25 ", b"WORLD 26 ")],
                                 lines[:start]+lines[start+1:start+2],
                                 lines[:start]+[b"LIFE 27 0 0\n"])):
            live = self.folder/str(i)
            live.mkdir()
            peer = Mock(slot=2, seq=0)
            peer._line = AsyncMock(side_effect=bad+[b""])
            with self.subTest(i=i), patch.object(earth.Pilot, "command") as command:
                with self.assertRaises(ValueError):
                    asyncio.run(earth.stream(peer, live, live, 6600, None, earth.WALL))
                command.assert_not_called()
                peer.writer.write.assert_called_once_with(earth.SUBSCRIBE)

    def test_v6_no_other_partial_or_credited_baseline(self):
        p1 = self.folder/"p1.log"
        normal = p1.read_text()
        p2 = self.early_guest()
        admitted, raw = p1.read_text(), p2.read_text()
        earth.sockets(self.folder, self.frames, 6600, earth.WALL)
        with self.assertRaises(ValueError):
            earth.sockets(self.folder, self.frames, 6600, earth.ONWARD)
        p1.write_text(normal)
        with self.assertRaisesRegex(ValueError, "admission"):
            earth.sockets(self.folder, self.frames, 6600, earth.WALL)
        p1.write_text(admitted)
        state, world = raw.splitlines()[2:4]
        for old, new in (
                ("LEVEL 1 Earth_20", "LEVEL 2 Earth_20"),
                ("STATE 25", "STATE 24"), ("WORLD 25", "WORLD 26"),
                (state, state.replace(" 0 ", " 1 ")),
                (state, "STATE 25 1 2 3 0 1 2 3"),
                (world, world.replace("12 -1", "12 12")),
                (world, world.replace("12 -1", "11 -1")),
                (world, world+"\n"+state+"\n"+world),
                (world, "SAMPLE 25 0\n"+world),
                (world, world+"\nINPUTT 1 0 0"),
                ("TIMED 1\n", ""), ("GENERATIONS 1 2", "GENERATIONS 1 3"),
                ("HEADING 1", "HEADING 1\nLEVEL 1 Earth_20"),
                ("LIFE 26 0 0\n", ""), ("LIFE 26", "LIFE 27"),
                ("SAMPLE 26 0", "SAMPLE 26 1"), ("ACTIVE 26 1", "ACTIVE 26 3"),
                ("LIFE 27 0 0\n", ""), ("INPUTT 1 0 0", "INPUTT 1 0 25")):
            self.assertIn(old, raw)
            self.assertNotEqual(old, new)
            p2.write_text(raw.replace(old, new, 1))
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                earth.sockets(self.folder, self.frames, 6600, earth.WALL)
        p2.write_text(raw)
        native = self.folder/"native.input.log"
        text = native.read_text()
        native.write_text(text.replace("FRAME 50 25", "POLL 50 2 1 0 0 0 OK 0\nFRAME 50 25"))
        with self.assertRaises(ValueError):
            earth.sockets(self.folder, self.frames, 6600, earth.WALL)
        native.write_text(text)
        self.frames[25]["OWNERS"][1] = "2"
        with self.assertRaises(ValueError):
            earth.sockets(self.folder, self.frames, 6600, earth.WALL)

    def test_join_without_guest_door_credit(self):
        self.check()
        obs = earth.observations(self.frames)
        self.assertIsNone(obs["gate"]["p2_plane"])
        self.assertIsNone(obs["gate"]["first_p2_travel"])
        self.assertEqual(obs["gate"]["first_p2_key"], 196)
        self.frames[60]["WORLD"][1] = "12"
        with self.assertRaisesRegex(ValueError, "vacant"):
            self.check()

    def test_empty_first_frame_still_requires_each_poll(self):
        path = self.folder/"native.input.log"
        text = path.read_text()
        self.check()
        for old, new in (("FRAME 2 1", "FRAME 5 1"), ("FRAME 2 1", "FRAME 2 1\nFRAME 2 1"),
                         ("POLL 4 1 1 0 0 0 OK 0\n", ""), ("POLL 6 1 1 0 0 1 OK 0\n", ""),
                         ("POLL 6 1 1 0 0 1", "POLL 6 1 1 0 0 0"),
                         ("POLL 8 1 2 1 0 0 OK 0\n", ""), ("FRAME 6 3\n", "")):
            self.assertIn(old, text)
            path.write_text(text.replace(old, new, 1))
            with self.subTest(old=old), self.assertRaises(ValueError):
                self.check()

    def test_solo_first_poll_opens_log_and_retains_native_clock(self):
        path = self.folder/"native.input.log"
        text = path.read_text().replace("FRAME 2 1\n", "")
        path.write_text(text)
        self.check()
        tail = "POLL 401 1 67 1 0 2 OK 0\n"
        path.write_text(text+tail)
        report = {}
        earth.sockets(self.folder, self.frames, 3300, earth.DECK, report)
        self.assertEqual(report["mailboxes"]["first"], 2)
        self.assertEqual(report["mailboxes"]["polls"], 199+25)
        self.assertTrue(report["mailboxes"]["trailing"])
        for before, after in (
                ("POLL 4 1 1 0 0 0", "POLL 4 1 1 1 0 0"),
                ("POLL 4 1 1 0 0 0 OK 0\n", ""),
                ("POLL 6 1 1 0 0 1", "POLL 6 1 1 0 0 0"),
                ("FRAME 4 2", "FRAME 4 3"),
                ("FRAME 6 3\n", ""),
                ("FRAME 8 4", "FRAME 8 4\nFRAME 8 4"),
                ("POLL 10 1", "POLL 7 1"),
                ("POLL 352 2 1 0 0 0 OK 0\n", ""),
                ("FRAME 352 176", "POLL 352 2 1 0 0 0 OK 0\nFRAME 352 176"),
                ("FRAME 400 200\n", ""),
                (tail, tail+tail),
                (tail, "POLL 401 2 10 2 1 2 OK 0\n")):
            self.assertIn(before, text+tail)
            path.write_text((text+tail).replace(before, after, 1))
            with self.subTest(before=before, after=after), self.assertRaises(ValueError):
                earth.sockets(self.folder, self.frames, 3300)
        path.write_text(text)
        self.frames[1]["SAMPLES"][1] = "1"
        with self.assertRaisesRegex(ValueError, "solo mailbox startup"):
            earth.sockets(self.folder, self.frames, 3300)

    def test_solo_pre_level_heartbeat_committed_at_world_one(self):
        self.journals(late_boot=True)
        for revision in earth.WALL_ROUTES:
            report = {}
            pilot = earth.sockets(self.folder, self.frames, 6600, revision, report)
            self.assertEqual(report["mailboxes"]["boot"], dict(tick=1, sequence=2, source=0))
            self.assertEqual(report["mailboxes"]["first"], 2)
            self.assertEqual(pilot.join, 176)
        with self.assertRaisesRegex(ValueError, "solo mailbox startup"):
            earth.sockets(self.folder, self.frames, 6600, earth.ONWARD)
        for name, old, bad in (
                ("p1", "INPUTT 2 0 0", "INPUTT 2 1 0"),
                ("p1", "INPUTT 2 0 0", "INPUTT 2 0 1"),
                ("p1", "INPUTT 2 0 0\nLEVEL 1 Earth_20", "LEVEL 1 Earth_20\nINPUTT 2 0 0"),
                ("p1", "SAMPLE 2 0", "SAMPLE 2 2"),
                ("relay.input", "RECV 2 1 1 2 0 1", "RECV 2 1 1 2 0 0"),
                ("relay.input", "RECV 2 1 1 2 0 1 0 STALE", "RECV 2 1 1 2 0 1 1 OK"),
                ("relay.input", "COMMIT 3 1 1 2 0 1 0 STALE", "COMMIT 3 1 1 2 0 2 0 STALE"),
                ("relay.input", "COMMIT 3 1 1 2 0 1 0 STALE", "COMMIT 3 1 1 2 0 1 1 OK"),
                ("relay.input", "COMMIT 3 1 1 2 0 1 0 STALE", "COMMIT 3 1 1 0 0 1 0 EXPIRED"),
                ("relay.input", "COMMIT 3 1 1 2", "COMMIT 4 1 1 2"),
                ("relay.input", "COMMIT 3 1 1 2", "COMMIT 3 1 2 2"),
                ("relay.input", "COMMIT 0 1 1 1 0 0 0 STALE\n", ""),
                ("relay.input", "RECV 7 1 1 3 0 3 3 OK", "RECV 7 1 1 3 0 3 0 STALE"),
                ("native.input", "POLL 4 1 2 0 0 0", "POLL 4 1 1 0 0 0"),
                ("native.input", "POLL 4 1 2 0 0 0", "POLL 4 1 2 1 0 0"),
                ("native.input", "POLL 4 1 2 0 0 0", "POLL 4 1 2 0 0 1"),
                ("native.input", "POLL 4 1 2 0 0 0 OK 0", "POLL 4 1 2 0 0 15 EXPIRED 0"),
                ("native.input", "POLL 6 1 2 0 0 1", "POLL 6 1 2 0 0 0"),
                ("native.input", "FRAME 4 2", "FRAME 4 3")):
            path = self.folder/(name+".log")
            original = path.read_text()
            self.assertIn(old, original)
            path.write_text(original.replace(old, bad, 1))
            with self.subTest(bad=bad), self.assertRaises((ValueError, KeyError)):
                earth.sockets(self.folder, self.frames, 6600, earth.WALL)
            path.write_text(original)
        for t in (1, 2):
            for kind, idx in (("KEYS", 0), ("SAMPLES", 1), ("OWNERS", 1)):
                row = self.frames[t][kind]
                row[idx] = "1"
                with self.subTest(t=t, kind=kind), self.assertRaises(ValueError):
                    earth.sockets(self.folder, self.frames, 6600, earth.WALL)
                row[idx] = "0"

    def test_blank_parked_poll_bracketed_by_replacement_only(self):
        # Reduced 3-tick cadence: old neutral 65 at 193..195, receive
        # at 391, failed read at 392, commit at 393, FRAME at 394.
        native = self.folder/"native.input.log"
        text = native.read_text().replace("FRAME 2 1\n", "")
        text = text.replace("POLL 392 1 66 1 0 0 OK 0", "POLL 392 1 0 0 0 3 OPEN 2")
        text = text.replace("FRAME 392 196", "FRAME 394 196")
        text = text.replace("394 1 66 1 0 1", "394 1 66 1 0 0").replace("396 1 66 1 0 2", "396 1 66 1 0 1")
        relay = self.folder/"relay.input.log"
        relay.write_text(relay.read_text().replace("COMMIT 391 1 1 66", "COMMIT 393 1 1 66")
                         .replace("391 2 2 8", "393 2 2 8"))
        # Guest still polls its own fresh commit at this tick.
        native.write_text(text.replace("POLL 392 2", "POLL 393 2"))
        self.frames[196]["SAMPLES"][:2] = ["0", "0"]
        log = self.folder/"p1.log"
        log.write_text(log.read_text().replace("SAMPLE 196 66", "SAMPLE 196 0"))

        def check(revision=earth.ONWARD):
            report = {}
            earth.sockets(self.folder, self.frames, 6600, revision, report)
            self.assertEqual(report["mailboxes"]["neutral_miss"],
                             dict(tick=196, seat=1, errno=2, age=3, recovered=66))

        check()
        check(earth.WALL)
        with self.assertRaises(ValueError):
            check(earth.REVISION)
        for name, old, bad in (
                ("native.input", "3 OPEN 2", "0 OPEN 2"),
                ("native.input", "3 OPEN 2", "2 OPEN 2"),
                ("native.input", "3 OPEN 2", "15 OPEN 2"),
                ("native.input", "3 OPEN 2", "3 OPEN 13"),
                ("native.input", "3 OPEN 2", "3 INVALID 2"),
                ("native.input", "3 OPEN 2", "3 EXPIRED 2"),
                ("native.input", "392 1 0 0 0", "392 1 65 1 0"),
                ("native.input", "392 1 0 0 0", "392 1 0 0 1"),
                ("native.input", "392 1 0 0 0", "392 2 0 0 0"),
                ("native.input", "393 2 8 2 1 0 OK 0", "393 2 0 0 0 3 OPEN 2"),
                ("native.input", "393 2 8 2 1 0 OK 0", "393 2 8 2 1 15 EXPIRED 0"),
                ("native.input", "394 1 66 1 0 0", "394 1 65 1 0 4"),
                ("native.input", "394 1 66 1 0 0", "394 1 66 1 0 1"),
                ("native.input", "394 1 66 1 0 0 OK 0", "394 1 0 0 0 3 OPEN 2"),
                ("relay.input", "RECV 391 1", "RECV 392 1"),
                ("relay.input", "COMMIT 393 1", "COMMIT 392 1"),
                ("relay.input", "COMMIT 393 1 1 66 0 195 1 OK", "COMMIT 393 1 1 0 0 195 0 EXPIRED"),
                ("relay.input", "COMMIT 393 1 1 66 0", "COMMIT 393 1 1 66 1"),
                ("relay.input", "COMMIT 393 1 1 66", "COMMIT 393 1 2 66"),
                ("relay.input", "RECV 391 1 1 66 0 195 195", "RECV 391 1 1 66 0 195 192"),
                ("p1", "SAMPLE 196 0", "SAMPLE 196 65"),
                ("p1", "INPUTT 66 0 195", "INPUTT 66 1 195"),
                ("p2", "SAMPLE 196 8", "SAMPLE 196 7")):
            path = self.folder/(name+".log")
            original = path.read_text()
            self.assertIn(old, original)
            path.write_text(original.replace(old, bad, 1))
            with self.subTest(old=old, bad=bad), self.assertRaises((ValueError, KeyError)):
                check()
            path.write_text(original)
        for name, i, bad in (("KEYS", 0, "1"), ("SAMPLES", 0, "1"), ("SAMPLES", 1, "65"),
                             ("OWNERS", 0, "3"), ("STATE", 0, "-15488.5")):
            row = self.frames[196][name]
            old, row[i] = row[i], bad
            with self.subTest(name=name), self.assertRaises(ValueError):
                check()
            row[i] = old

    def test_reject_replacement_unpaired_or_unverified_guest(self):
        self.check()
        for name, before, after in (
                ("p1", "GENERATIONS 1 2", "GENERATIONS 1 3"),
                ("p2", "ACTIVE 64 1", "ACTIVE 64 3"),
                ("p2", "PLATFORM 26", "PLATFORM 27"),
                ("p2", "INPUTT 1 0 0", "INPUTT 1 0 174"),
                ("p2", "ACTIVE 176 3", "ACTIVE 176 1"),
                ("native.input", "POLL 352 2 1 0 0 0 OK 0\n", ""),
                ("test.movement", "MOVE1 176", "MOVE1 175"),
                ("test.movement", "1 1 -15488.89", "1 1 -15488.5"),
                ("test.heading", "53600", "16385"),
                ("test.life", "169 84 1 1", "169 84 1 3"),
                ("test.life", "CURRENT", "FLOOR"),
                ("test.life", "JOINPLACE 176", "JOINPLACE 177"),
                ("test.life", "JOINPLACE 176 2 2 CURRENT -15488.89 3384.25 -7286.25\n", ""),
                ("test.life", "LIFE 180", "DEATH_VIEW 178 2 22 0\nLIFE 180")):
            path = self.folder/(name+".log")
            text = path.read_text()
            self.assertIn(before, text)
            path.write_text(text.replace(before, after, 1))
            with self.subTest(name=name, before=before), self.assertRaises((ValueError, KeyError)):
                self.check()
            path.write_text(text)


class Native(unittest.TestCase):
    """Entry/lease clock vectors, independent of the pilot and rider vectors."""
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.trace = Path(tmp.name)/"test.trace"
        self.trace.write_text(
            "VISIT 1 Earth_20\nEDGE 2 Earth_20 50 15 27 0 1 2\nEDGE 6 Earth_20 50 15 27 0 2 5\n"
            "EDGE 9 Earth_20 60 18 29 0 4 2\nENTRY 9 BEGIN 60\n"
            "EDGE 66 Earth_20 50 15 27 0 5 6\nEDGE 66 Earth_20 50 15 27 0 6 4\n"
            "EDGE 94 Earth_20 50 15 27 0 4 2\n"
            "EDGE 159 Earth_20 60 18 29 0 2 3\nENTRY 159 END 60\n"
            "EDGE 201 Earth_20 22 14 18 0 1 7\nEDGE 201 Earth_20 22 14 18 0 7 5\n"
            "EDGE 286 Earth_20 22 14 18 0 5 6\nEDGE 512 Earth_20 22 14 18 0 6 2\n")
        self.trace.with_suffix(".trace.ai").write_text("Earth_20 512 22 1 eCond_HierIsSonOfActor 1\n")
        self.frames = {}
        move, axes, life, levels = [], [], [], []
        for t in range(1, 551):
            pos = (earth.LEDGE[0]-max(0, min(t, 502)-195)*.13, *earth.LEDGE[1:])
            f = self.frames[t] = frame(pos, earth.STATION, 0, t)
            if t == 169:
                f["WORLD"][2] = "2"
                f["WORLD"].append("84,GenCheckpoint,CHR_CheckP,14,0,0,-15488.6,3384.3,-7286.1")
                life.append("MARKER_SAVE Earth_20 169 84 1 3 0 -15488.5986 3384.29712 -7286.10498 "
                            "-15488.8887 3384.25415 -7286.24951")
            key = 8 if 195 <= t <= 502 else 0
            f["KEYS"][1] = str(key)
            point = self.frames.get(t-1, f)["STATE"][4:]
            move.append(f"MOVE1 {t} 2 2 Earth_20 {key} 29439 {key} 767 1 14 "+" ".join(point))
            if key:
                axes.append(f"HEADING1 {t} 2 2 Earth_20 8 2 {t} 16385 0 1")
            levels.append(f"LEVEL {t} {t} Earth_20")
            if t % 60 == 0:
                life.append(f"LIFE {t} 0 0 3 3 0")
        for name, lines in (("movement", move), ("heading", axes), ("life", life), ("interaction", levels)):
            self.trace.with_suffix(f".{name}.log").write_text("\n".join(lines)+"\n")

    def check(self):
        report = {}
        earth.entry(self.trace, self.frames, report)
        dispatch, calls = earth.controller(self.trace, self.frames, report)
        self.assertEqual(calls[dispatch], [(1, earth.SON, 1)])
        self.assertEqual(len(earth.guest_steps(self.trace, self.frames, dispatch)), 550)

    def test_activation_probe_is_separate_from_controller_and_wall_proof(self):
        ordinary = earth.plan(6600, "0"*64, earth.TURN)
        self.assertNotIn("ai_watch", ordinary)
        self.assertEqual(earth.plan(6600, "0"*64, earth.TURN, wall_probe=True),
                         dict(ordinary, ai_watch="22,48,91,92,93,94"))
        with self.assertRaises(ValueError):
            earth.plan(6600, "0"*64, earth.WALL, wall_probe=True)
        report = {}
        earth.entry(self.trace, self.frames, report)
        path = self.trace.with_suffix(".trace.ai")
        base = path.read_text()
        extra = ("Earth_20 513 91 1 eCond_Equal 1\n"
                 "Earth_20 513 92 1 eProc_ChangeOneCustomBit -1\n"
                 "Earth_20 514 93 1 eProc_ChangeOneCustomBit -1\n"
                 "Earth_20 514 93 2 eProc_KillPerso -1\n"
                 "Earth_20 515 94 1 eCond_GreaterOrEqual 1\n"
                 "Earth_20 515 94 1 eProc_ChangeOneCustomBit -1\n"
                 "Earth_20 515 94 2 eProc_ChangeOneCustomBit -1\n")
        path.write_text(base+extra)
        wall = earth.defaultdict(list)
        with self.assertRaisesRegex(ValueError, "Foreign AI"):
            earth.controller(self.trace, self.frames, report, wall_calls=wall)
        _, calls = earth.controller(self.trace, self.frames, report, wall_calls=wall, wall_probe=True)
        self.assertEqual(calls, {512: [(1, earth.SON, 1)]})
        self.assertFalse(wall)
        probe = report["wall_probe"]
        self.assertEqual(probe["48"], [])
        self.assertEqual(probe["collider_polls"]["count"], 0)
        self.assertEqual([x[:2] for x in probe["94"]], [(515, 1), (515, 1), (515, 2)])
        path.write_text(base+extra+"Earth_20 516 48 1 eCond_HitByCollider 0\n"
                                  "Earth_20 518 48 1 eCond_HitByCollider 1\n")
        earth.controller(self.trace, self.frames, report, wall_calls=wall, wall_probe=True)
        self.assertEqual(report["wall_probe"]["collider_polls"], dict(count=2, first=516, last=518))
        self.assertEqual(report["wall_probe"]["48"], [(518, 1, "eCond_HitByCollider", 1)])
        self.assertEqual(list(wall), [516, 518])
        self.assertFalse(any(op[1] == "eProc_KillPerso" for ops in wall.values() for op in ops))

    def test_activation_probe_rejects_foreign_or_unclocked_helpers(self):
        report = {}
        earth.entry(self.trace, self.frames, report)
        path = self.trace.with_suffix(".trace.ai")
        base = path.read_text()
        for row in ("Earth_20 513 95 1 eCond_Equal 1", "Earth_20 513 93 3 eCond_Equal 1",
                    "Earth_20 513 94 1 eCond_HitByCollider 1", "Earth_20 513 94 2 eProc_KillPerso -1",
                    "Earth_20 513 92 1 eCond_GreaterOrEqual -1", "Earth_20 513 91 1 eProc_ChangeMap -1",
                    "Earth_20 511 94 1 eProc_ChangeOneCustomBit -1", "Earth_20 551 93 1 eCond_Equal 1",
                    "Earth_30 513 93 1 eCond_Equal 1"):
            path.write_text(base+row+"\n")
            with self.subTest(row=row), self.assertRaises(ValueError):
                earth.controller(self.trace, self.frames, report, wall_calls={}, wall_probe=True)

    def test_late_failure_cannot_pass_full_native_audit(self):
        life = self.trace.with_suffix(".life.log")
        life.write_text(life.read_text()+"DEATH_VIEW 549 2 22 0\n")
        window = {t: self.frames[t] for t in range(1, 541)}
        self.assertEqual(len(earth.guest_steps(self.trace, window, 512, prefix=True)), 540)
        with self.assertRaisesRegex(ValueError, "Interrupted life"):
            self.check()
        life.write_text(life.read_text().replace("DEATH_VIEW 549", "DEATH_VIEW 539"))
        with self.assertRaisesRegex(ValueError, "Interrupted life"):
            earth.guest_steps(self.trace, window, 512, prefix=True)

    def test_controller_steps_and_generation(self):
        self.check()
        for suffix, before, after in (
                (".trace", "ENTRY 159 END 60", "ENTRY 159 END 61"),
                (".trace", "50 15 27 0 4 2", "50 15 26 0 4 2"),
                (".trace", "22 14 18 0 6 2", "22 14 18 0 6 8"),
                (".trace.ai", "512 22", "512 23"),
                (".interaction.log", "LEVEL 260 260", "LEVEL 260 261"),
                (".movement.log", "MOVE1 421 2 2", "MOVE1 421 2 3"),
                (".heading.log", "8 2 369 16385", "8 2 369 1"),
                (".life.log", "169 84 1 3 0", "169 84 1 3 1"),
                (".life.log", "169 84 1 3 0", "169 80 1 3 0"),
                (".life.log", "-15488.8887", "-15478.8887"),
                (".life.log", "LIFE 300 0", "LIFE 300 2")):
            path = self.trace.with_suffix(suffix)
            original = path.read_text()
            self.assertIn(before, original)
            path.write_text(original.replace(before, after, 1))
            with self.subTest(suffix=suffix), self.assertRaises(ValueError):
                self.check()
            path.write_text(original)
        self.frames[411]["STATE"][4] = "0"
        with self.assertRaisesRegex(ValueError, "discontinuity"):
            self.check()


if __name__ == "__main__":
    unittest.main()
