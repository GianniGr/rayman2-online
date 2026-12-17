"""Offline input and host-position comparison tests."""
import contextlib
import io
from pathlib import Path
import tempfile
import unittest

if __package__:
    from .ability_live import compare_pair, route_inputs
else:
    from ability_live import compare_pair, route_inputs


class AbilityPairTests(unittest.TestCase):
    def setUp(self):
        private=tempfile.TemporaryDirectory()
        self.addCleanup(private.cleanup)
        self.folder=Path(private.name)
        self.world=self.folder/"test.world.log"
        self.rows={}
        with self.world.open("w") as out:
            for t in range(1,6):
                out.write(f"KEYS {t} 1 1 1 {9 if t==2 else 1}\n"
                          f"OWNERS {t} 1 2 3 4\nLIFE {t} {8 if t==5 else 0} 0 0 0 0\n"
                          f"STATE {t} 0 0 0 1 0 0 -2\nEXTRA {t} 12 0 0 -3 13 30 0 0 -{t} 14 30\n"
                          f"WORLD {t} 11 12 0 0\n")
                for seat in (2,3,4):
                    self.rows[t,seat]=f"MOVE1 {t} {seat} {seat} Water_10 1 15 1 0 0 0 0 0 -1".split()

    def compare(self,seat=4):
        report={"pair_p1":seat,"trials":[{"start":1,"end":5}]}
        with contextlib.redirect_stdout(io.StringIO()):
            compare_pair(self.folder,report,self.rows)
        return report["comparison"]

    def test_idle_default_and_optional_mask_copy(self):
        self.assertEqual(route_inputs([1,4,8]),(0,1,4,8))
        for seat,mask in ((2,1),(3,4),(4,8)):
            self.assertEqual(route_inputs([1,4,8],seat),(mask,1,4,8))

    def test_same_frame_pose_and_hp_per_seat(self):
        for seat in (2,3,4):
            report=self.compare(seat)
            self.assertEqual(report["lowest_z"],[0,-seat])
            self.assertEqual(report["last_live"][1][2:],(11,10+seat))
        self.assertEqual(report["first_death"],(5,8))
        self.assertEqual(report["matched_active_ticks"],3)
        self.assertEqual(report["unequal_input_ticks"],[2])
        self.assertEqual(report["first_gap_over_one"],2)

    def test_missing_native_delivery(self):
        self.rows[3,4][7]="0"
        with self.assertRaisesRegex(RuntimeError,"controls at 3"):
            self.compare()

    def test_changed_lease(self):
        self.world.write_text(self.world.read_text().replace("OWNERS 2 1 2 3 4","OWNERS 2 1 2 3 5"))
        with self.assertRaisesRegex(RuntimeError,"stable route owners"):
            self.compare()


if __name__=="__main__":
    unittest.main()
