"""Offline raw replay and in-memory counterexamples. No writes to captures."""
from copy import deepcopy
import unittest
from unittest.mock import patch

from qa import morb_parked as parked

m = parked.m


class ParkedTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder = m.ROOT/"buildlogs/evidence/diagnostic-morb-vo85x4kj"
        if not cls.folder.is_dir():
            raise unittest.SkipTest("r22 parked capture not installed")
        cls.result = parked.audit(cls.folder)
        cls.trace, = cls.folder.glob("*.trace")
        cls.frames = m.host_frames(cls.folder)
        cls.points = {t: m.pose(f) for t, f in cls.frames.items()}
        cls.clock = {int(row[2]): int(row[1]) for row in m.rows(cls.trace.with_suffix(".interaction.log"))
                     if row[0] == "LEVEL"}

    def setUp(self):
        self.report = deepcopy(self.result)

    def test_invisible_transfer_only(self):
        r = self.report
        self.assertTrue(r["parked_support"] and r["peer_agreement"])
        self.assertFalse(r["submap_proven"])
        self.assertEqual((r["switch_edges"], r["placements"], r["calls"]), ([], [], []))
        self.assertEqual(r["clone_leases"], {2: 2, 3: 3, 4: 4})
        self.assertEqual(r["peers"][2]["releases"], [1350, 1351, 1854, 2512, 2513])
        self.assertEqual((r["movements"], r["headings"]), (7650, 1091))
        self.assertEqual((r["unseen"]["first_inside"], r["middle_init"]), (1284, 1285))
        self.assertEqual((r["unseen"]["samples"], r["unseen"]["false_checks"]), (1066, 908))
        self.assertIsNone(r["decks"][21]["first_display"])
        self.assertEqual([r["support"][u]["grounded_steps"] for u in (22, 21, 20)], [814, 45, 485])
        self.assertEqual(r["support"][21], dict(board=1718, grounded_steps=45, first_ground_clip=1742,
                                               jump=1764, removed=1765, jump_sample=["2", "632"]))
        self.assertEqual(r["wall_contact"], 2496)
        self.assertEqual(r["late_contacts"], [2539, 2547, 2548, 2550])

    def test_all_sockets_require_the_rider_feed(self):
        pilot = m.Pilot(4)
        commands = {0: (0,)*4}
        commands.update((t, pilot.inputs(t, self.frames[t])) for t in range(3, len(self.frames), 3))
        polls = m.mailboxes(self.folder, len(self.frames))
        commits = m.relay_samples(self.folder, self.frames[1]["OWNERS"])

        def verify(seat, rider_feed=True):
            m.peer_check(self.folder, seat, self.frames, commands, polls, commits, 4, rider_feed=rider_feed)

        with self.assertRaisesRegex(ValueError, "P1 incomplete at 1"):
            verify(1, False)
        for seat in m.SEATS:
            log = list(m.rows(self.folder/f"p{seat}.log", socket=True))
            log = [r for r in log if r[:2] != ["PLATFORM", "1718"]]
            with patch.object(m, "rows", return_value=iter(log)), self.assertRaisesRegex(ValueError, "incomplete"):
                verify(seat)
        with patch.dict(polls, {(1764, 2): (632, 1, 18)}), self.assertRaisesRegex(ValueError, "unbound input"):
            verify(2)
        with patch.dict(commits, {(2, 573): (1584, 6, 1585)}), self.assertRaisesRegex(ValueError, "unbound input"):
            verify(2)

    def test_reject_display_other_rider_and_fabricated_initialization(self):
        def verify():
            parked.unseen(self.trace, self.frames, self.points, self.clock, self.report)
            parked.intervals(self.frames, self.points, self.report)

        for field in ("WORLD", "PLATFORM", "KEYS"):
            f = deepcopy(self.frames[1749])
            if field == "KEYS":
                f[field][0] = "2"
            else:
                f[field] = [s.replace(",14,", ",46,").replace(",R2", ",R1")
                            if s.startswith("21,") else s for s in f[field]]
            with patch.dict(self.frames, {1749: f}), self.assertRaises(ValueError, msg=field):
                verify()
        with patch.dict(self.report, middle_init=1284), self.assertRaisesRegex(ValueError, "initialization"):
            verify()
        ai = [row for row in m.rows(self.trace.with_suffix(".trace.ai")) if row[1:3] != ["1750", "21"]]
        with patch.object(m, "rows", return_value=iter(ai)), self.assertRaisesRegex(ValueError, "I3 sequence"):
            verify()

    def test_reject_motion_or_heading_splices(self):
        rides = parked.intervals(self.frames, self.points, self.report)
        rows = m.rows
        for suffix, t, col, bad in ((".movement.log", 1586, 11, "-13798.875"),
                                     (".movement.log", 1720, 9, "24"),
                                     (".movement.log", 1742, 3, "7"),
                                     (".movement.log", 1765, 9, "25"),
                                     (".movement.log", 2372, 12, "4925.57"),
                                     (".heading.log", 1764, 7, "633"),
                                     (".heading.log", 2373, 8, "0")):
            def changed(path):
                for row in rows(path):
                    if path.name.endswith(suffix) and row[1:3] == [str(t), "2"]:
                        row[col] = bad
                    yield row

            with patch.object(m, "rows", changed), self.assertRaises(ValueError, msg=(suffix, t, col)):
                moves, axes = parked.movement(self.trace, self.frames, self.points, rides, self.report)
                parked.transfers(self.frames, self.points, rides, moves, axes, self.report)

    def test_require_the_actual_launch_command_and_heading(self):
        rides = parked.intervals(self.frames, self.points, self.report)
        moves, axes = parked.movement(self.trace, self.frames, self.points, rides, self.report)
        with patch.dict(self.report["press_sources"], {1764: 1758}), self.assertRaisesRegex(ValueError, "launch"):
            parked.transfers(self.frames, self.points, rides, moves, axes, self.report)
        # Idle jump first turns with sample 835 two frames after takeoff.
        with self.assertRaisesRegex(ValueError, "launch"):
            parked.transfers(self.frames, self.points, rides, moves, axes-{(2373, 2)}, self.report)


if __name__ == "__main__":
    unittest.main()
