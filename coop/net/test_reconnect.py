"""Run from the kit root with python -B -m unittest net.test_reconnect -v."""
from hashlib import sha256
import unittest

from .party import Lease
from .reconnect import Recovery


class ReconnectTests(unittest.TestCase):
    def setUp(self):
        self.now, self.released = 0, []
        artificial = iter(bytes([i]) * 32 for i in range(1, 20))
        self.r = Recovery("test", 4, 2, clock=lambda: self.now,
                          mint=lambda n: next(artificial),
                          on_release=self.released.append)
        self.a, self.key = self.r.join()
        self.b, self.other = self.r.join()
        self.world = dict(session="test", map_revision=4, tick=90,
                          switches={}, plates={}, doors={}, unlocks=[])
        self.actors = {1: {"x": 4}, 2: {"x": 5}}
        self.scene = {"active": False}
        self.old = self.digest(self.a)
        self.assertTrue(self.r.ack(self.a, 1, self.old))
        self.assertTrue(self.r.ack(self.b, 1, self.digest(self.b)))

    def digest(self, lease):
        data = self.r.baseline(lease, self.world, self.actors, self.scene)
        return sha256(data).digest()

    def test_reserved_seat_and_rotation(self):
        r = self.r
        self.assertTrue(r.drop(self.a))
        self.assertFalse(r.accepts_input(self.a, 1))
        self.assertTrue(r.accepts_input(self.b, 1))
        self.assertEqual(r.snapshot().loading, 1)
        self.assertIsNone(r.join())
        for invalid in (self.other, b"x" * 32, None, "test"):
            self.assertIsNone(r.resume(invalid))
        new, key = r.resume(self.key)
        self.assertEqual(new.seat, self.a.seat)
        self.assertGreater(new.generation, self.a.generation)
        self.assertFalse(r.accepts_input(new, 1))
        digest = self.digest(new)
        for stale in (self.a, Lease(new.seat, new.generation)):
            self.assertFalse(r.ack(stale, 1, digest))
            self.assertFalse(r.drop(stale))
        self.assertFalse(r.ack(new, 1, self.old))
        self.assertTrue(r.ack(new, 1, digest))
        self.assertFalse(r.ack(new, 1, digest))
        self.assertTrue(r.accepts_input(new, 1))
        self.assertTrue(r.drop(new))
        self.assertIsNone(r.resume(self.key))
        self.assertIsNotNone(r.resume(key))

    def test_dead_stays_dead_through_map_load(self):
        r = self.r
        self.assertTrue(r.set_dead(1, 1, True))
        r.drop(self.a)
        new, _ = r.resume(self.key)
        first = self.digest(new)
        epoch = r.begin_load(5)
        self.assertFalse(r.ack(new, epoch, first))
        with self.assertRaises(ValueError):
            self.digest(new)
        self.world.update(map_revision=5, tick=0)
        second = self.digest(new)
        third = self.digest(new)
        self.assertFalse(r.ack(new, epoch, second))
        self.assertFalse(r.ack(new, 1, third))
        self.assertTrue(r.ack(new, epoch, third))
        self.assertFalse(r.accepts_input(new, epoch))
        self.assertEqual(r.snapshot().dead, 1)

    def test_timeout_and_unfinished_resume(self):
        r = self.r
        r.drop(self.a)
        r.drop(self.b)
        self.now = 29
        new, _ = r.resume(self.key)
        digest = self.digest(new)
        self.now = 30
        self.assertFalse(r.ack(new, 1, digest))
        self.assertIsNone(r.resume(self.other))
        self.assertEqual(self.released, [1, 2])
        self.assertEqual(r.snapshot().occupied, 0)
        self.assertEqual(r.join()[0].seat, 1)

    def test_partial_or_stale_snapshot(self):
        self.r.drop(self.a)
        new, _ = self.r.resume(self.key)
        for changes in ({"tick": 89}, {"session": "other"}):
            with self.assertRaises(ValueError):
                self.r.baseline(new, {**self.world, **changes}, self.actors, self.scene)
        del self.actors[2]
        with self.assertRaises(ValueError):
            self.digest(new)
        self.assertFalse(self.r.accepts_input(new, 1))
