import unittest
from .party import Party
from .flow import Flow


class TestFlow(unittest.TestCase):
    def setUp(self):
        p = self.p = Party()
        self.a, self.b = p.join(), p.join()
        for seat in (self.a, self.b):
            self.assertTrue(p.ready(seat, 1))
        self.entry = bytes((0, 3, 5))
        self.f = Flow(p, 8, "levelA", [("levelA", "levelB", self.entry)])

    def test_nested_scene_and_map_change(self):
        f = self.f
        self.assertTrue(f.begin(1, 2, 77))
        self.assertTrue(f.encounter(1, 77, 1, 2))
        self.assertFalse(f.encounter(1, 77, 1, 3))
        self.p.set_dead(self.a, 1, True)
        f.director.begin(10, 1)
        self.assertEqual(f.sample(1)["playable"], 0)
        self.assertTrue(f.director.finish(1, 1))
        state = f.sample(2)
        self.assertTrue(state["scene"]["revive_blocked"])
        self.assertEqual(state["playable"], 2)
        self.assertFalse(f.exit(1, "levelB", self.entry))
        self.assertTrue(f.encounter(1, 77, 2, 3, finished=True))
        self.assertFalse(f.encounter(1, 77, 3, 3, finished=True))
        self.assertFalse(f.exit(1, "levelB", bytes(3)))
        self.assertTrue(f.exit(1, "levelB", self.entry))
        self.assertEqual(f.transition(), (2, ("level", "levelB", self.entry)))
        self.assertIsNone(f.transition())
        self.assertFalse(self.p.accepts_input(self.a, 1))

    def test_wipe_supersedes_exit(self):
        self.assertTrue(self.f.exit(1, "levelB", self.entry))
        for seat in (self.a, self.b):
            self.p.set_dead(seat, 1, True)
        self.assertEqual(self.f.sample(1)["pending"], ("restore", "levelA", None))
        self.assertEqual(self.f.transition()[0], 2)
        self.assertIsNone(self.f.transition())
