"""From the kit root run python -B -m unittest net.test_cinematics -v."""
import unittest
from .party import Party
from .cinematics import Cinematics


class TestCinematics(unittest.TestCase):
    def setUp(self):
        self.p = Party()
        self.a, self.b = self.p.join(), self.p.join()
        self.r = self.p.snapshot().epoch
        self.p.set_dead(self.b, self.r, True)
        for peer in (self.a, self.b):
            self.p.ready(peer, self.r)
        self.c = Cinematics(self.p, "host-A")
        self.assertTrue(self.c.begin(7, 1, skippable=True))

    def test_dead_viewer_votes_and_boss_survives_skip(self):
        c, r = self.c, self.r
        self.assertTrue(c.signal(self.a, r, 1, "ready"))
        self.assertEqual(c.step(10, outer_locked=True)["phase"], "waiting")
        self.assertTrue(c.signal(self.b, r, 1, "ready"))
        self.assertEqual(c.step(11, outer_locked=True)["start"], 11)
        for _ in range(2):
            self.assertTrue(c.signal(self.a, r, 1, "skip"))
        s = c.step(12, outer_locked=True)
        self.assertEqual((s["ready"], s["votes"], s["phase"]), (3, 1, "playing"))
        self.assertTrue(c.signal(self.b, r, 1, "skip"))
        s = c.step(13, outer_locked=True)
        self.assertEqual((s["phase"], s["held"]), ("skipping", True))
        self.assertFalse(c.accepts_input(self.a, r, 2))
        self.assertFalse(c.finish(r, 2))
        self.assertTrue(c.finish(r, 1))
        s = c.step(14, outer_locked=True)
        self.assertEqual((s["scene"], s["held"], s["revive_blocked"]), (0, False, True))
        self.assertFalse(c.accepts_input(self.a, r, 0))
        self.assertTrue(c.accepts_input(self.a, r, s["control_epoch"]))
        self.assertFalse(c.accepts_input(self.b, r, s["control_epoch"]))
        self.assertFalse(c.step(15, outer_locked=False)["revive_blocked"])
        self.assertEqual(self.p.snapshot().dead, 2)

    def test_late_join_and_replacement_do_not_inherit_votes(self):
        c, r = self.c, self.r
        for peer in (self.a, self.b):
            c.signal(peer, r, 1, "ready")
        c.step(1, outer_locked=False)
        self.assertTrue(c.signal(self.b, r, 1, "skip"))
        self.p.leave(self.b)
        new, third, fourth = self.p.join(), self.p.join(), self.p.join()
        self.assertFalse(c.signal(new, r, 1, "ready"))
        self.p.ready(new, r)
        self.assertFalse(c.signal(self.b, r, 1, "ready"))
        s = c.step(2, outer_locked=False, frame=19)
        self.assertEqual((s["scene"], s["start"], s["frame"]), (7, 1, 19))
        self.assertEqual((s["audience"], s["ready"], s["votes"]), (15, 1, 0))
        self.assertTrue(s["revive_blocked"])
        self.assertTrue(c.signal(self.a, r, 1, "skip"))
        for peer in (new, third, fourth):
            self.p.leave(peer)
        self.assertEqual(c.step(3, outer_locked=False)["phase"], "skipping")

    def test_stale_epoch_serial_and_tick(self):
        c, r = self.c, self.r
        self.assertTrue(c.finish(r, 1))
        self.assertFalse(c.begin(7, 1))
        self.assertTrue(c.begin(7, 2))
        self.assertFalse(c.signal(self.b, r, 1, "ready"))
        self.assertFalse(c.finish(r, 1))
        self.p.leave(self.b)
        self.assertTrue(c.signal(self.a, r, 2, "ready"))
        self.assertEqual(c.step(9, outer_locked=False)["phase"], "playing")
        self.assertFalse(c.signal(self.a, r, 2, "skip"))
        with self.assertRaises(ValueError):
            c.step(9, outer_locked=False)
        self.p.begin_load()
        with self.assertRaises(RuntimeError):
            c.step(10, outer_locked=False)
        fresh = Cinematics(self.p, "host-A")
        self.assertTrue(fresh.begin(7, 2))
        self.assertFalse(fresh.finish(r, 2))
