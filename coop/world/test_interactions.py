import json
import unittest

if __package__:
    from .interactions import World
else:
    from interactions import World


class WorldTests(unittest.TestCase):
    def setUp(self):
        self.w = World("A", 7, {"lever": False}, {"pad": 2},
                       {"bridge": ["lever"], "gate": ["lever", "pad"],
                        "hatch": ["pad"]},
                       {"gate": "route", "hatch": "route"})

    def test_team(self):
        w = self.w
        self.assertEqual(w.step("A", 7, 1, 9, {"lever": (4, True)}, {"pad": 9}),
                         ["route"])
        full = json.loads(json.dumps(w.baseline()))
        self.assertTrue(all(full["doors"].values()))
        self.assertEqual(w.step("A", 7, 2, 1, {"lever": (4, False)}, {"pad": 9}), [])
        self.assertEqual(w.baseline()["plates"], {"pad": 1})
        self.assertEqual(w.baseline()["doors"],
                         {"bridge": True, "gate": False, "hatch": False})
        self.assertEqual(full["plates"], {"pad": 9})

    def test_wipe(self):
        w = self.w
        w.step("A", 7, 5, 1, {"lever": (1, True)}, {"pad": 1})
        w.checkpoint()
        self.assertEqual(w.step("A", 7, 6, 3, {"lever": (2, False)}, {"pad": 3}),
                         ["route"])
        w.rollback(8, 0)
        self.assertEqual(w.baseline()["plates"], {"pad": 0})
        self.assertTrue(w.baseline()["doors"]["bridge"])
        self.assertFalse(w.baseline()["doors"]["hatch"])
        self.assertIsNone(w.step("A", 7, 99, 3, {}, {"pad": 3}))
        self.assertEqual(w.step("A", 8, 1, 3, {}, {"pad": 3}), [])
        self.assertEqual(w.baseline()["unlocks"], ["route"])

    def test_rejection_is_atomic(self):
        w = self.w
        w.step("A", 7, 4, 1, {}, {"pad": 0})
        old = w.baseline()
        for session, tick in [("B", 5), ("A", 4), ("A", 3)]:
            self.assertIsNone(w.step(session, 7, tick, 3, {}, {"pad": 3}))
        for invalid in [{}, {"pad": 16}, {"pad": True}]:
            with self.assertRaises(ValueError):
                w.step("A", 7, 5, 1, {"lever": (1, True)}, invalid)
        self.assertEqual(w.baseline(), old)

    def test_return_to_map(self):
        w = World("A", 9, {}, {"pad": 1}, {"gate": ["pad"]},
                  {"gate": "route"}, earned=["route"])
        self.assertEqual(w.step("A", 9, 0, 8, {}, {"pad": 8}), [])
        self.assertTrue(w.baseline()["doors"]["gate"])
