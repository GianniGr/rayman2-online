"""Offline only. T106_EVIDENCE points to the primary buildlogs/evidence directory."""
from contextlib import redirect_stderr
from io import StringIO
import json
import math
import os
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import patch

from net import checkpoints
from qa import charge_live as c


ROOT = Path(os.environ.get("T106_EVIDENCE", c.survey.EVIDENCE))
MINE = ROOT/"diagnostic-wipe-el85_a5c"
MORB = ROOT/"diagnostic-morb-e92n7w2e"
CHARGE = ROOT/"diagnostic-charge-tbajiepp"
PLANKS = ROOT/"diagnostic-charge-f_o5g1w2"
BEAM1 = ROOT/"diagnostic-charge-zy5seb8k"
NET1 = ROOT/"diagnostic-charge-i6iuzd6a"
PIPE1 = ROOT/"diagnostic-charge-e1j3cimw"
RIDER = ROOT/"diagnostic-charge-w5xvtgng"


class Controls(unittest.TestCase):
    def test_explicit_opt_in(self):
        with patch.object(c, "record", side_effect=AssertionError), redirect_stderr(StringIO()):
            for args in ([], ["--rec"], ["--record", "--archives"], ["--audit", str(MINE), "--record"],
                         ["--diagnose", str(CHARGE), "--record"]):
                with self.subTest(argv=args), self.assertRaises(SystemExit) as exc:
                    c.main(args)
                self.assertEqual(exc.exception.code, 2)

    def test_retail_and_primary_controls(self):
        with patch.object(c.host, "session", side_effect=AssertionError):
            report = c.archives(ROOT)
        self.assertEqual(report["mine_hits"], {1: 562, 2: 620, 3: 620, 4: 619})
        self.assertEqual(report["mine_deaths"], {1: 666, 2: 724, 3: 724, 4: 723})
        self.assertEqual(report["verified_charged_wipes"], 0)
        self.assertTrue(report["peer_agreement"])

    def test_no_legacy_or_zero_fallback(self):
        with self.assertRaisesRegex(ValueError, "fresh charge"):
            c.audit(MINE)
        with self.assertRaisesRegex(ValueError, "power journals"):
            c.contact(sorted(MINE.glob("*.trace"))[0], {}, 267)
        with self.assertRaises(ValueError):
            c.selected(MINE, 813)

    def test_m62_encoding_and_wrong_operations(self):
        # Six-byte wire field only. No generated game, CP, ticket or trace.
        self.assertEqual(c.loss_field("Morb_10", 6, (2, 4, 0)).hex(), "060302040000")
        for bits, steps in ((0, ()), (2, (4, 0)), (6, ()), (6, (0,)), (6, (2, 0)),
                            (6, (4, 2, 0)), (6, (2, 0, 4, 0)), (6, (2, 4, 0, 0)), (7, (2, 4, 0))):
            with self.subTest(bits=bits, steps=steps), self.assertRaises(ValueError):
                c.loss_field("Morb_10", bits, steps)


class MorbRecording(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = c.host_frames(MORB)

    def test_four_original_socket_prefixes_and_riders(self):
        pilot = c.Pilot()
        commands = {t: pilot.step(t, self.frames[t]) for t in range(1, 1555)}
        self.assertEqual(pilot.transfer, 1407)
        for seat in c.SEATS:
            log = c.channel_rows(MORB/f"p{seat}.log", socket=True, frames=self.frames,
                                 keys=[], boundary=len(self.frames))
            sends = [(int(r[3]), int(r[2])) for r in log if r[0] == "INPUTT" and 0 < int(r[3]) < 1554]
            self.assertEqual(sends, [(t, commands[t][seat-1]) for t in range(3, 1554, 3)])
        self.assertEqual(commands[1554], c.IDLE)  # Original P2 requested 6 here.
        self.assertIsNone(pilot.contact)

    def test_no_role_swap_on_wire(self):
        f = self.frames[1752]
        view = c.scout_view(f)
        self.assertEqual((c.route.riders(view, 21), c.route.riders(view, 22)), (1, 2))
        self.assertEqual((c.route.riders(f, 21), c.route.riders(f, 22)), (2, 1))
        self.assertEqual(c.pose(view)[1], c.pose(f)[0])
        self.assertEqual(c.scout_view(view), f)

    def test_pontoon_glide_exit(self):
        keys = self.frames[3840]["KEYS"]
        send, = [int(r[2]) for r in c.rows(MORB/"p2.log") if r[0] == "INPUTT" and r[3] == "3840"]
        self.assertEqual((send, int(keys[9]) >> 16), (21, 22))
        self.assertEqual(c.pontoon(send, 22), 5)
        self.assertEqual(int(self.frames[3841]["KEYS"][9]) >> 16, 23)
        self.assertEqual(c.hp(self.frames[3925])[1], 7)
        miss = c.attempt(self.frames)
        self.assertEqual(miss["words"], [(1, 0)])
        self.assertEqual(miss["life"], [(1, 0), (4029, 2), (4629, 0)])
        self.assertFalse(miss["verified"])

    def test_lost_platform_is_not_neutral(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work)/"p2.log"
            original = (MORB/path.name).read_bytes().splitlines(keepends=True)
            path.write_bytes(b"".join(line for line in original if not line.startswith(b"PLATFORM 1752 ")))
            with self.assertRaisesRegex(ValueError, "Missing PLATFORM"):
                list(c.channel_rows(path, socket=True, frames=self.frames, keys=[], boundary=len(self.frames)))


class ChargeVisit(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = c.host_frames(CHARGE)

    def test_single_visit_is_a_miss_despite_real_ohr1(self):
        with patch.object(c.host, "session", side_effect=AssertionError):
            with self.assertRaisesRegex(ValueError, "Single visit.*2569.*#28"):
                c.audit(CHARGE)
            info = c.diagnose(CHARGE)
        self.assertFalse(info["verified"] or info["campaign_credit"] or info["wipe_ticket"])
        self.assertEqual(info["first_visit"], dict(steps=10800, first_local=1, last_local=10800))
        self.assertEqual(info["visits"], 1)
        self.assertEqual(info["profile"], c.LEGACY)
        self.assertEqual(info["pilot"]["transfer"], 1413)
        self.assertEqual(info["pilot"]["leg"], 9)
        self.assertEqual(info["markers"], [(135, 135, 4)])
        self.assertEqual(info["first_loss"], (2569, 1, 12, 9))
        self.assertEqual(info["p1_calls"], [(t, c.SUB) for t in (2569, 3017, 4697, 4849)] +
                         [(5622, "eProc_PlayerIsDeadWithPlacement")])
        self.assertEqual(info["life"], [(1, 0), (5622, 1), (6222, 0)])
        self.assertEqual(info["words"], [(1, 0)])
        self.assertEqual(info["next"], "P1 rider #28")
        self.assertEqual(info["nearest_deck"]["tick"], 4638)
        self.assertGreater(info["nearest_deck"]["dz"], 4.8)
        self.assertEqual(info["riders"][27][2:4], [(4482, 1), (4504, 0)])
        self.assertEqual(info["riders"][28], [(1, None), (3543, 0), (5623, None)])
        self.assertEqual(info["switch_edges"], [])
        self.assertEqual([r[1] for r in info["ohr1"]], ["MARK", "RAW"])
        self.assertEqual(info["ohr1"][1][-4:], ["0", "30", "110", "15"])
        self.assertEqual(info["snapshots"], [])
        self.assertEqual(info["sends"], {s: dict(count=3599, matches=True) for s in c.SEATS})
        # A real matched poll cannot forgive an expired source. Mine's
        # VEHICLE channel would stop Morb at SAMPLE 1, before this defect.
        self.assertEqual(info["replay_error"], "P1 unmatched native input at 2839")
        self.assertEqual(info["first_over_age"][1], dict(tick=2839, seq=992, source=2823,
                                                       commit=2832, key=9, poll=(992, 1, 9)))
        self.assertEqual([info["first_over_age"][s]["tick"] for s in c.SEATS], [2839]*4)
        self.assertIn("VEHICLE", c.wipe.CHANNELS)
        self.assertEqual(c.wipe.MAP, "Mine_10")

    def test_wall_pause_then_pull_in_and_jump_on_rim(self):
        old, new = c.Pilot(profile=c.LEGACY), c.Pilot()
        changes = {}
        for t in range(1, 3781):
            a, b = old.step(t, self.frames[t]), new.step(t, self.frames[t])
            if a != b:
                changes[t] = a[0], b[0]
        self.assertEqual(min(changes), 2439)
        self.assertEqual(changes[2439], (1, 0))
        self.assertNotIn(2472, changes)
        # After the first difference these are isolated control decisions
        # on recorded positions, not a predicted successful trajectory.
        self.assertEqual(changes[2511], (9, 10))
        self.assertEqual((new.pause, new.hop), (2439, 2973))
        self.assertEqual(changes[2973], (6, 22))
        self.assertEqual(changes[3780], (20, 4))

    def test_no_xy_skip_during_real_27_to_28_glide(self):
        pilot = c.Pilot()
        pilot.transfer, pilot.course.leg = 1413, 6
        jump = pilot.course.crossing
        jump.uid, jump.aim = 28, c.route.LOWER[28]
        jump.enter("jump", 4500, c.pose(self.frames[4500])[0])
        keys = {t: pilot.step(t, self.frames[t])[0] for t in range(4503, 4698, 3)}
        self.assertEqual(jump.applied, 4503)
        self.assertTrue(jump.released)
        self.assertEqual((jump.uid, jump.stage, jump.settled), (28, "jump", 0))
        self.assertFalse(any(keys[t] & c.JUMP for t in range(4563, 4698, 3)))
        self.assertEqual((keys[4590], keys[4638], keys[4695]), (5, 4, 2))
        for t in (4851, 5622, 6222):
            self.assertEqual(pilot.step(t, self.frames[t]), c.IDLE)

    def test_sinking_barrel_requires_two_supported_samples_and_empty_target(self):
        # Steering inputs only: vary the real missing support, live Z and
        # relative position. Never issue or accept a receipt from this view.
        f = self.frames[4638]

        def view(mask, clip=2, y=4892.84, target=0):
            state = ["-13664.7", str(y), "13320.2", *f["STATE"][3:]]
            keys = [*f["KEYS"][:8], str(clip << 16), *f["KEYS"][9:]]
            world = [v.replace("13321.1", "13320.1") if v.startswith("28,") else v for v in f["WORLD"]]
            riders = f["PLATFORM"][:1]
            for v in f["PLATFORM"][1:]:
                base, raw = v.rsplit(",R", 1)
                rider = {"28": mask, "56": target}.get(base.split(",")[0], raw)
                riders.append(f"{base},R{rider}")
            return dict(f, STATE=state, KEYS=keys, WORLD=world, PLATFORM=riders)

        pilot = c.Pilot(profile=c.PLANKS)
        pilot.transfer, pilot.course.leg = 1413, 6
        jump = pilot.course.crossing
        jump.uid, jump.aim = 28, c.route.LOWER[28]
        jump.enter("jump", 4500, c.pose(self.frames[4500])[0])
        pilot.step(4503, self.frames[4503])
        for t, frame in ((4710, view(2)), (4713, view(1, 22)), (4716, view(1))):
            self.assertEqual(pilot.step(t, frame), c.IDLE)
            self.assertEqual(jump.stage, "jump")
        self.assertEqual(pilot.step(4719, view(1, target=2)), c.IDLE)
        self.assertEqual((jump.stage, jump.uid), ("ride", 28))
        self.assertEqual(pilot.step(4722, view(1))[0], 1)
        self.assertTrue(pilot.step(4737, view(1, y=4891))[0] & c.JUMP)
        self.assertEqual((jump.stage, jump.uid), ("jump", 56))


class BeamCrossing(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = c.host_frames(PLANKS)

    def test_planks_is_a_clean_input_replay_but_a_missed_crossing(self):
        with patch.object(c.host, "session", side_effect=AssertionError):
            info = c.diagnose(PLANKS)
            with self.assertRaisesRegex(ValueError, "Single visit.*4303.*#56"):
                c.audit(PLANKS)
        self.assertEqual(info["profile"], c.PLANKS)
        self.assertEqual(info["sends"], {s: dict(count=3599, matches=True) for s in c.SEATS})
        self.assertIsNone(info["replay_error"])
        self.assertEqual(info["first_over_age"], {})
        self.assertFalse(info["verified"] or info["campaign_credit"] or info["wipe_ticket"])
        self.assertEqual(info["riders"][28][2:6], [(4244, 1), (4296, 0), (4434, 1), (4452, 0)])
        self.assertEqual(info["riders"][56], [(1, None), (3175, 0), (5178, None)])
        self.assertEqual(info["pilot"]["crossing"][-1][:3], (4293, "jump", 56))
        self.assertEqual(info["first_loss"], (4303, 1, 12, 9))
        self.assertEqual(info["nearest_deck"]["tick"], 4472)
        self.assertGreater(info["nearest_deck"]["xy"], 9)
        self.assertEqual(info["life"], [(1, 0), (4577, 1), (5177, 0)])
        self.assertEqual(info["words"], [(1, 0)])
        self.assertIsNone(info["regroup"])
        self.assertEqual(info["markers"], [(135, 135, 4)])

    def test_first_difference_is_after_supported_28(self):
        old, new = c.Pilot(profile=c.PLANKS), c.Pilot(profile=c.NET1)
        for t in range(1, 4272):
            self.assertEqual(old.step(t, self.frames[t]), new.step(t, self.frames[t]), t)
        self.assertEqual(old.step(4272, self.frames[4272]), (1, 0, 0, 0))
        for t in range(4272, 4303, 3):
            self.assertEqual(new.step(t, self.frames[t]), c.IDLE)
        self.assertEqual(new.course.crossing.events[-1][:3], (4272, "ride", 28))
        self.assertIsNone(new.run)

    def test_beam_phase_is_a_cue_only(self):
        pilot = c.Pilot()
        pilot.transfer, pilot.course.leg = 1425, 6
        jump = pilot.course.crossing
        jump.uid = 28
        jump.enter("ride", 4272, c.pose(self.frames[4272])[0])
        # Isolated decisions: hold a supported stance, then replay the
        # observed stride against later #97 heights. No receipt is made.
        for t in range(4272, 4393, 3):
            frame = self.frames[max(4272, t-99)]
            beam, = [v for v in self.frames[t]["WORLD"] if v.startswith("97,")]
            view = dict(frame, WORLD=[beam if v.startswith("97,") else v for v in frame["WORLD"]])
            self.assertEqual(pilot.step(t, view), (0 if t < 4371 else 1 if t < 4392 else 17, 0, 0, 0))
        self.assertEqual(pilot.run, 4371)
        self.assertEqual((jump.uid, jump.stage, jump.applied), (56, "jump", None))
        self.assertIsNone(pilot.contact)

    def test_no_run_from_a_falling_stale_or_missing_beam(self):
        pilot = c.Pilot()
        self.assertFalse(any(pilot.clear_run(t, self.frames[t]) for t in range(4110, 4170, 3)))
        self.assertFalse(pilot.clear_run(4368, self.frames[4368]))
        self.assertTrue(pilot.clear_run(4371, self.frames[4371]))
        f = self.frames[4374]
        missing = [v.replace("97,boite_laser", "98,boite_laser") for v in f["WORLD"]]
        self.assertFalse(pilot.clear_run(4374, dict(f, WORLD=missing)))
        self.assertFalse(pilot.clear_run(4377, self.frames[4377]))
        self.assertFalse(pilot.clear_run(4392, self.frames[4392]))

    def test_glide_requires_release_and_lift(self):
        for release, lift in ((True, True), (False, True), (True, False)):
            pilot = c.Pilot()
            jump = pilot.course.crossing
            jump.uid, jump.aim = 56, c.route.LOWER[56]
            jump.enter("jump", 3771, c.pose(self.frames[3771])[0])
            glide = []
            for t in range(3774, 3841, 3):
                f = self.frames[t]
                if not lift:
                    f = dict(f, STATE=self.frames[3774]["STATE"])
                if not release:
                    f = dict(f, KEYS=["17", *f["KEYS"][1:]])
                if pilot.lower(t, f, jump) & c.JUMP and t >= 3789:
                    glide.append(t)
            self.assertEqual(glide, list(range(3801, 3819, 3)) if release and lift else [])

    def test_wait_for_dock_then_jump_via_two_static_landings(self):
        pilot = c.Pilot(profile=c.BEAM1)
        pilot.transfer, pilot.course.leg = 1425, 6
        jump = pilot.course.crossing
        jump.uid = 29
        jump.enter("ride", 5100, c.route.LOWER[29])

        def view(pos, deck=None, held=False, clip=2):
            f = self.frames[4293]
            world = [",".join(v.split(",")[:6]+list(map(str, deck))) if deck and v.startswith("29,")
                     else v for v in f["WORLD"]]
            riders = [v.replace(",R0", ",R1") if deck and v.startswith("29,")
                      else v.replace(",R1", ",R0") for v in f["PLATFORM"]]
            keys = [str(c.JUMP if held else 0), *f["KEYS"][1:8], str(clip << 16), *f["KEYS"][9:]]
            return dict(f, STATE=[*map(str, pos), *f["STATE"][3:]], WORLD=world, PLATFORM=riders, KEYS=keys)

        dock = (*c.DOCK_END, 13321.85)
        off = (dock[0], dock[1]+1.5, dock[2])
        start = (dock[0]+1.9, dock[1], dock[2])
        self.assertEqual(pilot.step(5103, view(start, off)), c.IDLE)
        self.assertEqual(pilot.step(5106, view(start)), c.IDLE)
        self.assertFalse(pilot.step(5109, view(dock, dock))[0] & c.JUMP)
        self.assertTrue(pilot.step(5112, view(start, dock))[0] & c.JUMP)
        pilot.step(5115, view(start, held=True, clip=80))
        post = c.route.FOOTING["post"]
        pilot.step(5172, view(post, clip=22))
        self.assertEqual(pilot.step(5175, view(post)), c.IDLE)
        self.assertTrue(pilot.step(5178, view(post))[0] & c.JUMP)
        self.assertEqual((jump.uid, pilot.course.leg), ("shore", 6))
        pilot.step(5181, view(post, held=True, clip=4))
        for t in (5310, 5313):
            pilot.step(t, view(c.route.FOOTING["shore"]))
        self.assertEqual(pilot.course.leg, 11)


class Ferry(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = c.host_frames(BEAM1)

    def test_real_ride_is_neither_a_regroup_nor_a_wipe(self):
        with patch.object(c.host, "session", side_effect=AssertionError):
            info = c.diagnose(BEAM1)
            with self.assertRaisesRegex(ValueError, "Single visit.*None.*departure #29"):
                c.audit(BEAM1)
        self.assertEqual(info["profile"], c.BEAM1)
        self.assertEqual(info["sends"], {s: dict(count=3599, matches=True) for s in c.SEATS})
        self.assertIsNone(info["replay_error"])
        self.assertEqual(info["first_over_age"], {})
        self.assertEqual(info["health"], [(1, (12,)*4)])
        self.assertEqual(info["words"], [(1, 0)])
        self.assertEqual(info["life"], [(1, 0)])
        self.assertEqual(info["markers"], [(135, 135, 4)])
        self.assertEqual(info["pilot"]["beam_run"], 4362)
        self.assertEqual([r[:3] for r in info["pilot"]["crossing"][-4:]],
                         [(4383, "jump", 56), (4530, "ride", 56), (4554, "jump", 29), (4665, "ride", 29)])
        self.assertEqual(info["riders"][56][2:], [(4506, 1), (4557, 0), (5279, None)])
        self.assertEqual(info["riders"][29][-1], (4659, 1))
        self.assertEqual(info["after_boarding"], {})
        self.assertEqual(info["next"], "P1 departure #29")
        self.assertEqual(info["switch_active"], [(1, None), (5279, True)])
        self.assertEqual(info["range_128"], {0: dict(first=5279, last=10800, count=5522)})
        self.assertEqual(info["requests"], [])
        self.assertEqual(info["switch_edges"], [])
        self.assertIsNone(info["regroup"])
        self.assertFalse(info["verified"] or info["campaign_credit"] or info["wipe_ticket"])

    def test_real_prefix_and_far_stop(self):
        new, old = c.Pilot(profile=c.NET1), c.Pilot(profile=c.BEAM1)
        for t in range(1, 5406):
            self.assertEqual(new.step(t, self.frames[t]), old.step(t, self.frames[t]), t)
        self.assertEqual(old.step(5406, self.frames[5406]), c.IDLE)
        self.assertEqual(new.step(5406, self.frames[5406]), (5, 0, 0, 0))
        self.assertEqual(new.course.crossing.events[-1][:3], (5406, "run", 29))
        self.assertEqual(new.course.leg, 6)
        self.assertIsNone(new.link)

    def docked(self, profile=c.PROFILE):
        p = c.Pilot(profile=profile)
        p.transfer, p.course.leg = 1404, 6
        j = p.course.crossing
        j.uid = 29
        j.enter("ride", 4665, c.pose(self.frames[4665])[0])
        return p

    def view(self, xyz=None, key=0, clip=0, rider=1, carrier=None):
        # In-memory steering probes only. Never feed these to the audit.
        f = self.frames[5406]
        keys = [str(key), *f["KEYS"][1:8], str((clip << 16)+1), *f["KEYS"][9:]]
        platform = [v.replace(",R1", f",R{rider}") if v.startswith("29,") else v
                    for v in f["PLATFORM"] if rider is not None or not v.startswith("29,")]
        world = [v+f",{carrier << 4}" if carrier is not None and v.startswith("71,") else v
                 for v in f["WORLD"]]
        state = [*map(str, xyz), *f["STATE"][3:]] if xyz else f["STATE"]
        return dict(f, STATE=state, KEYS=keys, PLATFORM=platform, WORLD=world)

    def test_dock_needs_sustained_stop_support_and_a_live_deck(self):
        good = self.view()
        absent = dict(good, WORLD=[s.replace("29,tonneau_vase", "229,tonneau_vase") for s in good["WORLD"]])
        for bad in (self.view(rider=None), self.view(rider=0), self.view(rider=3), absent,
                    self.view(key=16), self.frames[5206], self.frames[5292]):
            p = self.docked()
            for t in range(5406, 5415, 3):
                self.assertEqual(p.step(t, good), c.IDLE)
            self.assertEqual(p.step(5415, bad), c.IDLE)
            self.assertEqual(p.step(5418, good), c.IDLE)
            self.assertEqual(p.course.crossing.stage, "ride")
        p = self.docked()
        for t in (5406, 5409, 5412, 5418, 5421, 5424):
            self.assertEqual(p.step(t, good), c.IDLE)
        self.assertEqual(p.step(5427, good)[0], 5)
        edge = (-13602.5, 4833.35, 13319.8)
        self.assertEqual(p.step(5430, self.view(edge, 5, 2, None)), c.IDLE)
        self.assertEqual(p.step(5433, self.view(edge, 5, 2)), c.IDLE)
        self.assertEqual(p.course.crossing.stage, "ride")
        self.assertEqual(c.onward({5406: good, 5409: self.view(rider=None)}, 5406), {})

    def test_diagonal_catch_climb_feedback_and_supported_shore(self):
        p = self.docked()
        j = p.course.crossing
        for t in range(5406, 5418, 3):
            command = p.step(t, self.view())
        self.assertEqual(command, (5, 0, 0, 0))
        edge = (-13602.5, 4833.35, 13319.8)
        for t, clip in ((5418, 12), (5421, 159)):
            self.assertEqual(p.step(t, self.view(edge, 5, clip))[0], 5)
        self.assertEqual(p.step(5424, self.view(edge, 5, 2)), (21, 0, 0, 0))
        self.assertEqual(j.uid, "net")
        self.assertEqual(p.step(5427, self.view(edge, 21, 80, 0))[0], 21)
        catch = (-13600, 4831, 13324)
        for t in range(5442, 5460, 3):
            self.assertEqual(p.step(t, self.view(catch, 5, 82, 0))[0], 5)
        self.assertEqual(p.step(5460, self.view(catch, 5, 31, None)), c.IDLE)
        self.assertEqual(j.stage, "jump")
        self.assertEqual(p.step(5463, self.view(catch, 5, 31, 0))[0], 1)
        self.assertEqual(j.stage, "climb")
        for t in (5520, 5523, 5526):
            self.assertEqual(p.step(t, self.view((-13600, 4831, 13330), 4, 34, 0))[0], 4)
        self.assertEqual(p.step(5529, self.view((-13600.3, 4831, 13330), 4, 34, 0))[0], 8)
        far = (-13588.4, 4839.8, 13330)
        self.assertEqual(p.step(5670, self.view(far, 8, 35, 0)), c.IDLE)
        self.assertEqual(p.step(5673, self.view(far, 8, 30, 0))[0], 22)
        self.assertEqual(j.uid, "shore")
        p.step(5676, self.view(far, 22, 4, 0))
        for t, clip in ((5820, 22), (5823, 2), (5826, 22), (5829, 2), (5832, 0)):
            p.step(t, self.view(c.route.FOOTING["shore"], 0, clip, 0))
            self.assertEqual(p.course.leg, 11 if t == 5832 else 6)

    def test_powered_lead_in_and_live_pipe_target_only(self):
        p = self.docked(c.NET1)
        p.course.leg = 12
        high = (-13582, 4900, 13337)
        self.assertEqual(p.step(6102, self.view(high, clip=96, carrier=2)), c.IDLE)
        self.assertIsNone(p.powered)
        p.step(6105, self.view(high, clip=2, carrier=1))
        self.assertFalse(p.flying)
        self.assertEqual(p.step(6141, self.view(high, clip=96, carrier=1)), c.IDLE)
        self.assertEqual(p.powered, 6141)
        mouth = self.view(c.PIPE, rider=0)
        absent = dict(mouth, WORLD=[v.replace("128,Gen_XAP", "228,Gen_XAP") for v in mouth["WORLD"]])
        self.assertEqual(p.step(6360, absent), c.IDLE)
        self.assertIsNone(p.course.target)
        self.assertEqual(p.step(6363, mouth), (2, 0, 0, 0))
        self.assertEqual(p.course.target, 128)
        self.assertEqual(p.step(6480, self.view(c.route.SWITCH[128], rider=0)), c.IDLE)
        self.assertIsNone(p.link)
        self.assertIsNone(p.contact)

    def test_glide_and_guest_release_are_separate_cues(self):
        p = c.Pilot(profile=c.NET1)
        p.link = 6600
        f = self.view(c.POWER, clip=22, rider=0)
        self.assertEqual(p.step(6810, f)[0], 0)
        self.assertIsNone(p.contact)
        p.contact = 6813
        self.assertEqual(p.step(6816, f)[0], 0)
        marker = dict(f, STATE=[*f["STATE"][:4], *map(str, c.MARKER)])
        self.assertEqual(p.step(6822, marker), (16, 0, 0, 0))
        self.assertEqual(p.step(6870, marker), c.IDLE)
        self.assertIsNone(p.drop)
        hit = dict(marker, WORLD=["7", *marker["WORLD"][1:]])
        self.assertNotEqual(p.step(6900, hit)[1], 0)
        self.assertEqual(p.step(6939, hit)[2:], (0, 0))
        self.assertNotEqual(p.step(6942, hit)[2], 0)
        self.assertIsNone(p.restart)


class Pipe(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = c.host_frames(NET1)

    def test_net1_flight_is_not_a_pipe_or_valid_input_replay(self):
        with patch.object(c.host, "session", side_effect=AssertionError):
            with self.assertRaisesRegex(ValueError, "Single visit.*2821.*#128 pipe"):
                c.audit(NET1)
            info = c.diagnose(NET1)
        self.assertEqual(info["profile"], c.NET1)
        self.assertEqual(info["after_boarding"],
                         dict(off=7710, net=7756, shore=8199, carry=8343, powered=8453))
        self.assertEqual(info["pilot"]["targets"], [])
        self.assertEqual(info["range_128"], {0: dict(first=7551, last=9335, count=1495)})
        self.assertEqual(info["p1_calls"][:3], [(t, c.SUB) for t in (2821, 8561, 8631)])
        self.assertEqual(info["markers"], [(135, 135, 4)])
        self.assertEqual(info["words"], [(1, 0)])
        self.assertEqual(info["sends"], {s: dict(count=3599, matches=True) for s in c.SEATS})
        self.assertEqual(info["replay_error"], "Invalid relay commit")
        self.assertFalse(any(info[k] for k in ("regroup", "requests", "switch_edges", "verified",
                                                "campaign_credit", "wipe_ticket")))

    def test_bend_hop_and_early_guidance_on_archived_views(self):
        before, after = c.Pilot(profile=c.NET1), c.Pilot()
        changes = {}
        for t, frame in self.frames.items():
            old, new = before.step(t, frame), after.step(t, frame)
            if old != new:
                self.assertEqual(old[1:], new[1:])
                changes[t] = old[0], new[0]
        self.assertEqual(after.bend, 2784)
        self.assertEqual(list(changes), [*range(2784, 2802, 3), *range(8457, 8560, 3)])
        self.assertEqual(changes[2784], (4, 20))
        self.assertEqual(changes[8457], (0, c.DOWN | c.RIGHT))
        self.assertEqual((after.detach, after.link, after.contact), (None, None, None))
        for held, clip in ((5, 81), (21, 215), (0, 2)):
            p = c.Pilot()
            p.course.entrance.stage, p.hop = "upper", 2697
            f = self.view(c.pose(self.frames[2784])[0], held, clip)
            self.assertEqual(p.climb(2784, f, 4), 4)

    def view(self, point, held=0, clip=92, guests=None, source=8562, bits=0, health=12, pickup=None):
        # Local decision probes, never passed to an audit or written to disk.
        f = self.frames[source]
        b, d, e = guests or c.pose(f)[1:]
        state = [*map(str, point), "1", *map(str, b)]
        extra = ["12", *map(str, d), *f["EXTRA"][4:6], *map(str, e), *f["EXTRA"][9:]]
        keys = [str(held), *f["KEYS"][1:8], str((clip << 16)+1), *f["KEYS"][9:]]
        cells = [*f["CELLS"][:30], str(bits), *f["CELLS"][31:]]
        world = [str(health), *f["WORLD"][1:]]
        if pickup is not None:
            world[2] = str(int(world[2])+1)
            world.append(",".join([*c.PICKUP, str(pickup), "0", "0", *map(str, c.POWER)]))
        return dict(f, STATE=state, EXTRA=extra, KEYS=keys, CELLS=cells, WORLD=world)

    def test_flight_needs_owner_continuity_then_press_release_and_switch(self):
        x, y, z = c.PIPE
        p = c.Pilot()
        p.transfer, p.course.leg = 1416, 12
        self.assertEqual(p.step(8454, self.frames[8454]), c.IDLE)
        self.assertEqual(p.step(8457, self.frames[8457]), (10, 0, 0, 0))
        def flying(dy):
            return self.view((x, y+dy, z+2), source=8457)
        self.assertEqual(p.step(8700, flying(-4)), c.IDLE)  # gap
        self.assertEqual(p.step(8703, flying(-3)), c.IDLE)  # level
        self.assertEqual(p.step(8706, self.view((x, y-2, z+2))), c.IDLE)
        self.assertEqual(p.step(8709, flying(-1)), c.IDLE)  # reacquire
        self.assertEqual(p.step(8712, flying(0)), c.IDLE)
        self.assertEqual(p.step(8715, flying(1)), (c.JUMP, 0, 0, 0))
        free = (x, y+3, z+1)
        self.assertEqual(p.step(8718, self.view(free, clip=8)), c.IDLE)
        self.assertIsNone(p.free)
        self.assertEqual(p.step(8721, self.view(free, c.JUMP, 8)), c.IDLE)
        self.assertEqual(p.step(8724, self.view(free, clip=92)), c.IDLE)
        self.assertEqual(p.step(8727, self.view(free, clip=8, source=8560)), c.IDLE)
        wrong = self.view(free, clip=8)
        wrong["WORLD"] = [s.replace("128,Gen_XAP", "128,Other") for s in wrong["WORLD"]]
        self.assertEqual(p.step(8730, wrong), c.IDLE)
        self.assertIsNone(p.course.target)
        self.assertEqual(p.step(8733, self.view(free, clip=8)), (c.DOWN, 0, 0, 0))
        self.assertEqual(p.course.attempts, [(8733, 128)])
        self.assertEqual(p.step(8736, self.view(c.route.SWITCH[128], clip=8)), c.IDLE)
        self.assertIsNone(p.link)

    def test_no_arrival_by_proximity_and_no_guest_until_parked_gain(self):
        p = c.Pilot()
        link = c.route.LINK[128]
        arrival = self.view(link, clip=8, guests=[link]*3)
        p.step(9000, arrival)
        self.assertIsNone(p.link)
        p.course.target = 128
        p.step(9001, self.view(link, clip=8, guests=[link, link, c.MARKER]))
        self.assertIsNone(p.link)
        self.assertTrue(all(p.step(9002, arrival)))
        park = (*c.STAND, c.MARKER[2])
        fall = (*link[:2], 13343)
        self.assertTrue(p.step(9036, self.view(fall, clip=8, guests=[park]*3))[0] & c.JUMP)
        self.assertFalse(p.step(9039, self.view(fall, c.JUMP, 21, [park]*3))[0] & c.JUMP)
        self.assertFalse(p.step(9072, self.view(fall, clip=8, guests=[park]*3))[0] & c.JUMP)
        self.assertEqual(p.step(9300, self.view(c.POWER, clip=22, guests=[park]*3)), c.IDLE)
        self.assertIsNone(p.contact)
        charged = self.view(c.POWER, clip=22, guests=[park]*3, bits=6, pickup=3)
        self.assertEqual(p.step(9303, charged), c.IDLE)
        self.assertIsNone(p.contact)
        live = self.view(c.POWER, clip=22, guests=[park]*3, pickup=6)
        self.assertEqual(p.step(9305, live), c.IDLE)
        self.assertEqual(p.step(9306, charged), (0, c.RIGHT, 0, 0))
        marker = self.view(c.POWER, clip=22, guests=[c.MARKER, park, park], bits=6)
        self.assertEqual(p.step(9330, marker), c.IDLE)
        self.assertEqual(p.step(9342, marker), c.IDLE)
        self.assertEqual(p.step(9345, marker), (16, 0, 0, 0))
        self.assertEqual(p.step(9351, marker), c.IDLE)
        wrong = self.view(c.POWER, clip=143, guests=[c.MARKER, park, park], bits=6, health=7)
        self.assertEqual(p.step(9402, wrong), c.IDLE)
        self.assertIsNone(p.drop)
        loss = self.view(c.POWER, clip=143, guests=[c.MARKER, park, park], bits=2, health=7)
        self.assertNotEqual(p.step(9405, loss)[1], 0)
        self.assertEqual(p.step(9444, loss)[2:], (0, 0))
        self.assertNotEqual(p.step(9447, loss)[2], 0)


class Link(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = c.host_frames(PIPE1)

    def test_pipe1_selected_but_did_not_regroup(self):
        with patch.object(c.host, "session", side_effect=AssertionError):
            info = c.diagnose(PIPE1)
            with self.assertRaisesRegex(ValueError, "Single visit.*None.*#128 regroup"):
                c.audit(PIPE1)
        self.assertEqual(info["profile"], c.PIPE1)
        self.assertEqual(info["first_visit"], dict(steps=10800, first_local=1, last_local=10800))
        self.assertEqual(info["literal_at"], 6536)
        self.assertEqual(info["range_128"][1], dict(first=6536, last=6536, count=1))
        self.assertEqual(info["requests"], [(6536, 128, 1)])
        self.assertEqual(info["placements"], [(6536, 15, 13)])
        self.assertEqual(info["link_seats"], {6536: [1, 3, 4]})
        self.assertEqual(info["markers"], [(135, 135, 4)])
        self.assertEqual(info["health"], [(1, (12,)*4)])
        self.assertEqual(info["words"], [(1, 0)])
        self.assertEqual([t for t, _ in info["credit"]], [1, 6165, 6224, 6536])
        self.assertEqual(info["sends"], {s: dict(count=3599, matches=True) for s in c.SEATS})
        self.assertEqual(info["replay_error"], "P1 unmatched native input at 6007")
        self.assertFalse(any(info[k] for k in ("regroup", "verified", "campaign_credit", "wipe_ticket")))
        self.assertIsNone(info["pilot"]["contact"])

    def test_high_line_then_one_guest_pulse_on_recorded_views(self):
        before, after = c.Pilot(profile=c.PIPE1), c.Pilot()
        changes = {}
        for t, f in self.frames.items():
            old, new = before.step(t, f), after.step(t, f)
            if old != new:
                changes[t] = old, new
        self.assertEqual(min(changes), 6114)
        self.assertEqual(changes[6114], ((6, 0, 0, 0), (10, 0, 0, 0)))
        self.assertTrue(all(6114 <= t < 6180 or 6489 <= t < 6507 for t in changes))
        self.assertEqual((after.detach, after.ejected, after.free), (6411, 6420, 6426))
        self.assertEqual(after.lift, 6489)
        self.assertEqual([(t, new[1:]) for t, (old, new) in changes.items() if any(new[1:])],
                         [(t, (c.JUMP, 0, 0)) for t in range(6489, 6507, 3)])
        self.assertTrue(all(old[0] == new[0] for t, (old, new) in changes.items() if t >= 6489))
        self.assertEqual((after.link, after.deploy, after.contact), (None, None, None))

    def test_no_blind_unboard_or_retry(self):
        f = self.frames[6489]
        def riders(mask):
            return dict(f, PLATFORM=[v.replace(",R2", f",R{mask}") if v.startswith("22,") else v
                                     for v in f["PLATFORM"] if mask is not None or not v.startswith("22,")])
        def without(uid):
            return dict(f, WORLD=[s.replace(f"{uid},", "999,", 1) if s.startswith(f"{uid},") else s
                                  for s in f["WORLD"]])
        for bad in (riders(None), riders(0), riders(3), without(22), without(128),
                    dict(f, KEYS=[f["KEYS"][0], "16", *f["KEYS"][2:]]),
                    dict(f, KEYS=[*f["KEYS"][:9], str(81 << 16), *f["KEYS"][10:]]),
                    dict(f, STATE=[*f["STATE"][:4], *map(str, c.MARKER)]),
                    dict(f, WORLD=["9", *f["WORLD"][1:]]), self.frames[6483]):
            p = c.Pilot()
            p.course.target = 128
            self.assertEqual(p.unboard(6486, self.frames[6486]), 0)
            self.assertEqual(p.unboard(6489, bad), 0)
            self.assertIsNone(p.lift)
        p = c.Pilot()
        p.course.target = 128
        self.assertEqual(p.unboard(6483, self.frames[6483]), 0)
        self.assertEqual(p.unboard(6489, f), 0)  # gap in support
        self.assertEqual(p.unboard(6492, self.frames[6492]), c.JUMP)
        self.assertEqual(p.unboard(6510, f), 0)
        self.assertEqual(p.unboard(6513, self.frames[6492]), 0)

    def test_early_deploy_only_after_all_four_arrive(self):
        # Decision probes only: put P2 beside P3 on the observed fall.
        p = c.Pilot()
        p.course.target = 128
        p.lift = 6489
        self.assertEqual(p.step(6536, self.frames[6536]), c.IDLE)
        self.assertIsNone(p.link)
        for t in range(6537, 6553):
            f = self.frames[t]
            view = dict(f, STATE=[*f["STATE"][:4], *f["EXTRA"][1:4]])
            key, *guests = p.step(t, view)
            self.assertTrue(all(guests))
            self.assertEqual(bool(key & c.JUMP), t == 6552)
        self.assertEqual((p.link, p.deploy, p.armed), (6537, 6552, 6552))
        self.assertIsNone(p.contact)


class Glide(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frames = c.host_frames(RIDER)

    def test_radius_crossing_without_a_native_distance_check(self):
        with patch.object(c.host, "session", side_effect=AssertionError):
            info = c.diagnose(RIDER)
        self.assertEqual(info["profile"], c.PIPE1)
        self.assertEqual(info["sends"], {s: dict(count=3599, matches=True) for s in c.SEATS})
        self.assertIsNone(info["replay_error"])
        self.assertEqual(info["placements"], [(6583, 15, 15)])
        self.assertEqual(info["range_163"], dict(checks=70, last=6863, inside=59,
                                                first_inside=6923, last_inside=6981, checks_inside=[]))
        trace, = RIDER.glob("*.trace.ai")
        ticks = [int(r[1]) for r in c.rows(trace) if r[2] == "163"]
        self.assertEqual((min(ticks), max(ticks)), (6584, 6866))
        flags = [next(int(x.split(",")[3]) for x in self.frames[t]["WORLD"] if x.startswith("163,"))
                 for t in (6866, 6867, 6952)]
        self.assertEqual(flags, [14, 46, 46])
        self.assertAlmostEqual(info["closest_p1"][0], .40518, places=4)
        self.assertEqual((info["markers"], info["words"]), ([(135, 135, 4)], [(1, 0)]))
        self.assertEqual(info["first_loss"], (7154, 1, 12, 7))
        self.assertFalse(info["verified"] or info["wipe_ticket"])

    def test_same_rider_and_glide_brake_guests_before_overshoot(self):
        before, after = c.Pilot(profile=c.PIPE1), c.Pilot(profile=c.GLIDE1)
        changes = []
        for t, f in self.frames.items():
            old, new = before.step(t, f), after.step(t, f)
            self.assertEqual(old[0], new[0])
            if not t % 3 and new != old:
                changes.append((t, old, new))
            if t == 6923:
                # First nominal If4 opportunity in radius. Recorded
                # guests are still moving outside the old stand window.
                self.assertIsNone(before.parked)
                self.assertIsNone(after.parked)
        self.assertEqual(changes[0], (6618, (10, 6, 6, 6), (10, 0, 0, 0)))
        self.assertTrue(all(new[1:] == (0, 0, 0) for t, old, new in changes))
        self.assertEqual((after.link, after.lift, after.deploy), (6583, None, 6621))
        self.assertIsNone(after.contact)
        self.assertGreater(math.dist(c.STAND, c.MARKER[:2])-c.BRAKE, 1.5)

    def test_return_needs_parked_live_to_retired_edge_and_pair(self):
        # Isolated button decisions only. Never feed these views to the
        # recorder, audit, or native receipt readers.
        live = self.frames[6924]
        p = c.Pilot(profile=c.RESERVE)
        p.course.target = 128
        p.step(6583, self.frames[6583])
        still = dict(live, KEYS=[*live["KEYS"][:1], "0", "0", "0", *live["KEYS"][4:]])
        pair = dict(still, CELLS=[*still["CELLS"][:30], "6", *still["CELLS"][31:]])
        retired = dict(pair, WORLD=[s.replace("163,megashoot,ARG_MegaShoot,46,",
                                              "163,megashoot,ARG_MegaShoot,43,") for s in pair["WORLD"]])
        for t in range(6900, 6912):
            self.assertEqual(p.step(t, still), c.IDLE)
        self.assertEqual(p.step(6912, pair), c.IDLE)  # still live
        self.assertEqual(p.step(6913, retired), c.IDLE)  # stale
        self.assertEqual(p.step(6914, live), c.IDLE)  # moving guests
        self.assertEqual(p.step(6915, retired), c.IDLE)
        self.assertIsNone(p.contact)
        for t in range(6916, 6930):
            self.assertEqual(p.step(t, still), c.IDLE)
        self.assertEqual(p.step(6930, retired), (0, c.RIGHT, 0, 0))
        self.assertEqual(p.contact, 6930)
        marker = dict(retired, STATE=[*retired["STATE"][:4], *map(str, c.MARKER)])
        for t in range(6950, 6990):
            self.assertEqual(p.step(t, marker), c.IDLE)
        self.assertIsNone(p.release)
        self.assertEqual(p.step(7154, self.frames[7154]), c.IDLE)  # actual uncharged hit
        self.assertIsNone(p.drop)
        hit = dict(marker, WORLD=["7", *marker["WORLD"][1:]],
                   CELLS=[*marker["CELLS"][:30], "2", *marker["CELLS"][31:]])
        for t, active in ((7155, 1), (7197, 2), (7239, 3)):
            keys = p.step(t, hit)
            self.assertEqual([i for i, key in enumerate(keys) if key], list(range(1, active+1)))
        lip = dict(hit, STATE=[*hit["STATE"][:4], *map(str, c.LIP), str(c.MARKER[2])])
        self.assertTrue(p.step(7242, lip)[1] & c.JUMP)
        self.assertFalse(p.step(7260, lip)[1] & c.JUMP)


class RealReceipts(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="t106-read-")
        self.addCleanup(temp.cleanup)
        self.proof = shutil.copytree(MINE/"proof", Path(temp.name)/"proof")
        self.traces = sorted(MINE.glob("*.trace"))
        self.row, self.state = ((self.proof/name).read_bytes() for name in c.wipe.PAIR)
        self.anchor, _ = c.decode(self.row, self.state, "Mine_10", 812)
        samples = c.wipe.samples(self.traces[0])
        self.raw = tuple(next(v for phase, _, s, _, v in samples if s == seat and phase == "DEATH_POSITIVE")
                         for seat in c.SEATS)
        self.events = self.proof/"events.jsonl"
        self.journal = [json.loads(r) for r in self.events.read_text().splitlines()]

    def check(self):
        c.tickets(self.proof, self.traces, "Mine_10", self.anchor, 813, self.raw, ())

    def save_events(self):
        self.events.write_text("".join(json.dumps(r)+"\n" for r in self.journal))

    def test_resealed_pair_and_coherent_echo_are_insufficient(self):
        self.check()
        for i in (0, 4, 20, 28, 44, 48, 52, 56, 88, 89, 90, 91, 92, 93, 94, 95, 96, 100, 103, 116, 127):
            for name in ("wipe-evidence.bin", "wipe-applied.bin"):
                body = bytearray((MINE/"proof"/name).read_bytes()[:-4])
                body[i] ^= 1
                damaged = body+checkpoints.checksum(body).to_bytes(4, "little")
                (self.proof/name).write_bytes(damaged)
            self.journal[4][5] = damaged.hex()
            self.save_events()
            with self.subTest(offset=i), self.assertRaises(ValueError):
                self.check()

    def test_child_delta_is_mandatory(self):
        self.journal[4][5] = None
        self.save_events()
        with self.assertRaisesRegex(ValueError, "child echo"):
            self.check()

    def test_reused_nonce(self):
        self.journal[4][4] = self.journal[0][4]
        self.save_events()
        with self.assertRaisesRegex(ValueError, "launch"):
            self.check()

    def test_previous_cannot_ack(self):
        (self.proof/"restore-result.txt").write_bytes(b"PREVIOUS\n")
        with self.assertRaisesRegex(ValueError, "primary OK"):
            self.check()

    def test_primary_digest_covers_positions(self):
        self.anchor, _ = c.decode(self.row.replace(b"-86.", b"-85.", 1), self.state, "Mine_10", 812)
        with self.assertRaisesRegex(ValueError, "wipe-evidence"):
            self.check()

    def test_wrong_capture_boundary_and_missing_registration(self):
        with self.assertRaises(ValueError):
            c.decode(self.row, self.state, "Mine_10", 266)
        body = bytearray(self.state[:-4])
        offset, = [i for i in range(108, len(body)-60, 28)
                   if c.survey.SCRIPT.unpack_from(body, i)[3:4] == (42,) and body[i+23] == 31]
        body[offset+23] = 30
        with self.assertRaises(ValueError):
            c.decode(self.row, body+checkpoints.checksum(body).to_bytes(4, "little"), "Mine_10", 812)

    def test_same_tick_hits_cannot_establish_three_ordered_losses(self):
        frames = c.host_frames(MINE)
        hits, _ = c.impacts(frames, self.anchor.key, 813)
        with self.assertRaisesRegex(ValueError, "separated"):
            c.charge_path(frames, 266, self.anchor.key, hits)
        frames[666]["LIFE"][1] = "0"
        with self.assertRaisesRegex(ValueError, "spectator timer"):
            c.impacts(frames, self.anchor.key, 813)

    def test_survey_requires_the_registered_cell(self):
        trace = self.proof/self.traces[0].name
        data = self.traces[0].with_suffix(".survey.log").read_bytes()
        trace.with_suffix(".survey.log").write_bytes(data.replace(b"CELL 30 0", b"CELL 29 0"))
        with self.assertRaisesRegex(ValueError, "native capture cells"):
            c.capture_cells(trace, "Mine_10", {267: self.anchor.world})

    def test_missing_ohr1_prefix_at_ack(self):
        folder = self.proof.parent
        shutil.copyfile(MINE/c.wipe.HEALTH_LOG, folder/c.wipe.HEALTH_LOG)
        digest = (MINE/"DIAGNOSTIC-START.txt").read_text().split()[2]
        before, after = c.wipe.health_logs(folder, digest, ["OHR1"], False)
        self.assertEqual((len(before), len(after)), (8, 4))
        (folder/c.wipe.AT_ACK).write_bytes((folder/c.wipe.BEFORE_RESTART).read_bytes())
        with self.assertRaisesRegex(ValueError, "echo evidence"):
            c.wipe.health_logs(folder, digest, ["OHR1"], False)


if __name__ == "__main__":
    unittest.main()
