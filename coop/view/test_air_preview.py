"""Synthetic negatives for the airborne journal replay."""
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest

from view.air_preview import audit_air


class JumpReplay(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.logs = Path(scratch.name)
        self.row = SimpleNamespace(client=1, seat=1)
        self.world = self.logs / "host.world.log"
        self.world.write_text("STATE 101 0 0 0 1 4 5 6\nSTATE 102 .125 0 .125 1 4 5 6\n"
                              "STATE 103 .25 0 .25 1 4 5 6\nSTATE 104 .25 0 .25 1 4 5 6\n")
        self.keys = {t: (17,)*8 + (262145,) for t in (101, 102, 103)}
        self.keys[104] = (0,)*8 + (196609,)
        (self.logs / "client-1.history.log").write_text("HISTORY 1 101 100 2 17 2 1 1 0\n")
        (self.logs / "client-1.correction.log").write_text(
            "CORRECTION 2 101 3 1 1 17 17 1 0 0 0 0 0 0 0 0 0 0 0\n"
            "CORRECTION 2 102 4 1 1 17 17 1 0 0 .125 0 .125 .125 0 .125 .125 0 .125\n"
            "CORRECTION 2 103 5 1 1 17 17 1 0 0 .25 0 .25 .25 0 .25 .25 0 .25\n"
            "CORRECTION 2 104 6 1 2 0 0 2 0 0 .25 0 .25 .25 0 .25 .25 0 .25\n")
        self.preview = (
            "AIR_PREVIEW 2 102 4 1 1 2 17 1 4 .0625 0 0 .0625 .125\n"
            "AIR_PRESENT 1 4 .0625 0 .0625 1\nAIR_PRESENT 2 4 .0625 0 .0625 1\n"
            "AIR_PREVIEW 2 103 5 1 1 2 17 2 4 .15625 0 1 .09375 .125\n"
            "AIR_PRESENT 1 5 .15625 0 .09375 1\nAIR_PRESENT 2 5 .15625 0 .09375 1\n")

    def verify(self, rows):
        (self.logs / "client-1.preview.log").write_text(rows)
        return audit_air(self.world, self.logs, self.row, self.keys)

    def test_paired_rises(self):
        proof = self.verify(self.preview)
        self.assertEqual((proof["paired"], proof["steering"], proof["max_steering_error"]), (2, 2, 0.))

    def test_reject_unsafe_or_unmatched_passes(self):
        for old, new in ((".09375", ".125"), (".09375", "-.09375"), (".15625", ".2"),
                         ("1 1 2 17", "1 1 3 17"), ("AIR_PRESENT 1", "AIR_PRESENT 2"),
                         (".0625 1\n", ".0625 0\n"), ("AIR_PRESENT 2 5", "AIR_PRESENT 2 4")):
            with self.subTest(old=old, new=new), self.assertRaises(RuntimeError):
                self.verify(self.preview.replace(old, new))

    def test_reject_landing_clip(self):
        self.keys[103] = self.keys[104]
        with self.assertRaisesRegex(RuntimeError, "Unverified jump"):
            self.verify(self.preview)

    def test_paced_rise_requires_a_burst_and_debits_only_excess(self):
        # Insert a .0625 step before the last .125 rise. Half the excess
        # comes out of the usual .0625 lead, including on both passes.
        self.world.write_text(self.world.read_text().replace(".25 0 .25", ".25 0 .3125")
                              .replace("STATE 104", "STATE 105")
                              .replace("STATE 103", "STATE 103 .1875 0 .1875 1 4 5 6\nSTATE 104"))
        self.keys[105] = self.keys[104]
        self.keys[104] = self.keys[103]
        correction = self.logs / "client-1.correction.log"
        correction.write_text(correction.read_text().replace("2 104 6", "2 105 6")
                              .replace("2 103 5", "2 104 5")
                              .replace(".25 0 .25 .25 0 .25\n", ".25 0 .3125 .25 0 .3125\n"))
        paced = (self.preview.replace("2 103 5", "2 104 5").replace(".09375", ".03125")
                 .replace("1 .03125 .125", "1 ASCENT .03125 .125"))
        self.assertEqual(self.verify(paced)["paired"], 2)
        for invalid in (paced.replace(" ASCENT", ""), paced.replace(".03125", ".0625"),
                        paced.replace("0 .0625 .125", "0 ASCENT .0625 .125"),
                        paced.replace("ASCENT", "PACE")):
            with self.assertRaises(RuntimeError):
                self.verify(invalid)

    def test_descending_burst_cannot_project_past_last_segment(self):
        with self.world.open("a") as out:
            out.write("STATE 105 .25 0 .1875 1 4 5 6\nSTATE 106 .25 0 .0625 1 4 5 6\n"
                      "STATE 107 .25 0 .0625 1 4 5 6\n")
        for tick in (104, 105, 106):
            self.keys[tick] = (0,)*8 + (393228,)
        self.keys[107] = (0,)*8 + (196609,)
        with (self.logs / "client-1.history.log").open("a") as out:
            out.write("HISTORY 2 104 102 4 0 2 1 1 0\n")
        with (self.logs / "client-1.correction.log").open("a") as out:
            out.write("CORRECTION 2 106 7 1 2 0 0 2 0 0 .25 0 .24 .25 0 .0625 .25 0 .0625\n"
                      "CORRECTION 2 106 8 1 2 0 0 2 0 0 .25 0 .04 .25 0 .0625 .25 0 .0625\n"
                      "CORRECTION 2 107 9 1 2 0 0 2 0 0 .25 0 .06 .25 0 .0625 .25 0 .0625\n")
        burst = ("AIR_PREVIEW 2 106 7 1 2 4 0 1 7 0 0 0 .09375 -.125\n"
                 "AIR_PRESENT 1 7 0 0 .09375 1\nAIR_PRESENT 2 7 0 0 .09375 1\n")
        result = self.verify(self.preview+burst)
        self.assertEqual((result["fall_pairs"], result["max_descent_lag"]), (1, .09375))
        with self.assertRaisesRegex(RuntimeError, "Height correction"):
            self.verify(self.preview+burst.replace(".09375", ".1875"))
        with self.assertRaisesRegex(RuntimeError, "Unconfirmed descent"):
            self.verify(self.preview+burst+burst.replace(" 7 ", " 8 "))
        self.keys[105] = self.keys[107]
        with self.assertRaisesRegex(RuntimeError, "Unconfirmed descent"):
            self.verify(self.preview+burst)
