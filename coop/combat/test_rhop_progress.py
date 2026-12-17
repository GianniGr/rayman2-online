"""Synthetic ending observations exercise each boundary independently."""
from pathlib import Path
import unittest

from combat.rhop_progress import progress


class RhopProgress(unittest.TestCase):
    def setUp(self):
        self.setup = dict(actor=20, activation=5, paired=80, final_map_requests=[61])
        self.pools = {11: (27, 36), 49: (1, 36), 50: (0, 36)}
        self.calls = [
            "Rhop_10 11 20 1 eProc_SetHitPoints -1", "Rhop_10 11 20 1 eProc_SetHitPointsMax -1",
            "Rhop_10 50 20 1 eFunc_SubAndGetHitPoints -1", "Rhop_10 51 20 1 eProc_ActivateObject -1",
            "Rhop_10 80 61 1 eProc_ChangeMap -1"]
        rows = [(5, 20, 16, 19, 20, 17), (10, 20, 16, 19, 24, 6), (12, 20, 16, 19, 6, 8),
                (50, 20, 16, 19, 15, 12), (53, 55, 15, 39, 1, 6), (59, 61, 35, 44, 1, 2)]
        self.visit = dict(level="Rhop_10", releases=[], applied={},
                          rows=[(line, t, ("Rhop_10", a, f, m, 0, x, y))
                                for line, (t, a, f, m, x, y) in enumerate(rows, 1)],
                          boundary=dict(event="EXIT", target="end_10", tick=80))

    def read(self):
        return progress(self.visit, self.setup, self.pools, self.calls)

    def test_departure_is_separate_from_release(self):
        self.assertEqual(self.read()["departure"], 80)
        self.assertIsNone(self.read()["release"])
        self.visit["applied"] = {1: ("BOSS", 2, 3), 4: ("END_BOSS", 2, 3)}
        self.visit["releases"] = [dict(token=3, group=2, frame=54)]
        self.visit["boundary"]["event"] = "WIPE"
        self.assertEqual(self.read()["release"]["frame"], 54)
        self.assertIsNone(self.read()["departure"])
        self.visit["releases"][0]["token"] = 4
        self.assertIsNone(self.read()["release"])

    def test_every_stage_required(self):
        for i in range(len(self.calls)):
            self.assertIsNone(progress(self.visit, self.setup, self.pools,
                                       self.calls[:i] + self.calls[i+1:])["departure"])
        for i in range(1, len(self.visit["rows"])):
            rows = self.visit["rows"]
            self.assertIsNone(progress(dict(self.visit, rows=rows[:i]+rows[i+1:]),
                                       self.setup, self.pools, self.calls)["departure"])
        self.setup["final_map_requests"] = [55]
        self.assertIsNone(self.read()["departure"])

    def test_fall_is_distinct_from_single_point_contact(self):
        self.pools[49] = (2, 36)
        self.assertIsNone(self.read()["terminal"])
        self.visit["rows"][3] = (4, 50, ("Rhop_10", 20, 16, 19, 0, 9, 12))
        self.assertEqual(self.read()["terminal"]["branch"], 9)
        self.assertEqual(self.read()["departure"], 80)
        for t, pool in ((50, (1, 36)), (50, (0, 48)), (11, (18, 36))):
            self.assertIsNone(progress(self.visit, self.setup, {**self.pools, t: pool},
                                       self.calls)["departure"])

    def test_checkpoint_guard_precedes_file_writes(self):
        root = Path(__file__).resolve().parents[1]
        source = (root / "checkpoint/oso_checkpoint.h").read_text()
        body = source.split("static int oso_cp_publish(", 1)[1].split("\n}", 1)[0]
        guard = body.index("if (oso_rhop_second_arena() ||")
        for operation in ("oso_cp_path(", "fopen(", "OSO_CP_SAVE(", "MoveFileExA("):
            self.assertLess(guard, body.index(operation))
