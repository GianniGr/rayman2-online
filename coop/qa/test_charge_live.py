"""Offline only. T106_EVIDENCE points to the primary buildlogs/evidence directory."""
from contextlib import redirect_stderr
from io import StringIO
import json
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

        pilot = c.Pilot()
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
