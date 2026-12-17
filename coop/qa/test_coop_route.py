"""Synthetic fixtures only. Run python -B -m unittest test_coop_route in qa."""
from copy import deepcopy
import unittest

from .coop_route import check


def fixture():
    rows = []
    for t, mask in enumerate([0, 0, 2, 3, 0, 0, 0], 1):
        state = dict(pose=[1, 2, 3, 4, 5, 6], hp=[0 if mask & b else 30 for b in (1, 2)],
                     dead=mask, credit=[1, 0, 1])
        views = {"1": deepcopy(state)}
        if t > 1:
            views["2"] = deepcopy(state)
        rows.append(dict(run="demo", tick=t, map="A" if t < 7 else "B",
                         host=state, views=views))
    rows[1].update(join=2, capture=2, items=[44])
    rows[4].update(restore=2, items=[44])
    rows[5]["exit"] = ["native", "B"]
    rows[6]["exit"] = ["native", "END"]
    return rows


class TestRoute(unittest.TestCase):
    def test_ok(self):
        self.assertEqual(check(fixture(), ["A", "B"])["maps"], 2)

    def test_reject(self):
        for i, patch in [(0, dict(join=2)), (2, dict(tick=2)), (3, dict(run="new")),
                         (4, dict(restore=9)), (4, dict(items=[])), (5, dict(views={})),
                         (5, dict(exit=["test", "B"])), (6, dict(map="A"))]:
            with self.subTest(row=i, patch=patch), self.assertRaises(ValueError):
                rows = fixture()
                rows[i].update(patch)
                check(rows, ["A", "B"])

    def test_incomplete(self):
        for missing in [0, 1, 2, 3, 4, 5, 6]:
            with self.subTest(missing=missing), self.assertRaises(ValueError):
                rows = fixture()
                del rows[missing]
                check(rows, ["A", "B"])

    def test_desync(self):
        rows = fixture()
        rows[3]["views"]["2"]["dead"] = 0
        with self.assertRaises(ValueError):
            check(rows, ["A", "B"])

    def test_bad_restore(self):
        rows = fixture()
        for state in [rows[4]["host"], *rows[4]["views"].values()]:
            state["pose"][3] += 1
        with self.assertRaises(ValueError):
            check(rows, ["A", "B"])
