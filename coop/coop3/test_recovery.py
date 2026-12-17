"""Synthetic recovery tests. Run python -B -m unittest coop3.test_recovery."""

import json
import unittest

from coop3.recovery import ClientStream, HostStream, Scope, WINDOW, HISTORY


def move(position, cmd):
    position["x"] += cmd["x"]
    return position


def image(x=0):
    return dict(movement={"x": x}, actors={"8:1": {"hp": 4}},
                world={"switch": False}, scene={"active": False},
                roster={"occupied": 1})


def wire(packet):
    return json.loads(json.dumps(packet))


class RecoveryTests(unittest.TestCase):
    def setUp(self):
        self.scope = Scope(1, 2, 1, 4, 1)
        self.h = HostStream(self.scope)
        self.c = ClientStream(self.scope, move)
        self.first = self.h.snapshot(1, image())
        self.assertTrue(self.c.accept(wire(self.first)))
        self.assertTrue(self.h.confirm(wire(self.c.receipt())))

    def test_short_tap_out_of_order_and_lost_ack(self):
        down, up = self.c.queue(1, 3), self.c.queue(0, 2)
        self.assertEqual(self.c.predicted["x"], 5)
        self.assertTrue(self.h.receive(up))
        self.assertFalse(self.h.consume(2, self.fail))
        self.assertEqual(self.c.pending(), [down, up])
        self.assertTrue(self.h.receive(down))
        self.assertFalse(self.h.receive(up))
        self.assertFalse(self.h.consume(3, lambda cmd: False))
        self.assertEqual(self.h.ack, 0)
        seen = []

        def apply(cmd):
            seen.append(cmd["buttons"])
            return True

        self.assertTrue(self.h.consume(4, apply))
        self.assertFalse(self.h.consume(4, apply))
        # Host corrected x to 10. Only serial 2 should replay.
        packet = self.h.snapshot(4, image(10))
        self.assertFalse(self.h.receive(down))
        self.assertTrue(self.c.accept(wire(packet)))
        self.assertEqual(self.c.state["movement"]["x"], 10)
        self.assertEqual(self.c.predicted["x"], 12)
        self.assertEqual(self.c.pending(), [up])
        self.assertTrue(self.h.consume(5, apply))
        self.assertTrue(self.c.accept(self.h.snapshot(5, image(11))))
        self.assertEqual(self.c.predicted["x"], 11)
        self.assertEqual(self.c.pending(), [])
        self.assertEqual(seen, [1, 0])

    def test_delta_after_lost_packet_and_deletion(self):
        record = image()
        record["extra"] = {"visible": True}
        self.h.snapshot(2, image(42))
        packet = self.h.snapshot(3, record)
        self.assertEqual(packet["base"], 1)
        self.assertEqual(packet["changed"], {"extra": {"visible": True}})
        self.assertTrue(self.c.accept(packet))
        packet["changed"]["extra"].clear()
        self.assertEqual(self.c.state, record)
        self.assertTrue(self.h.confirm(self.c.receipt()))
        final = image()
        final["world"]["switch"] = 0
        delta = self.h.snapshot(4, final)
        self.assertEqual(delta["removed"], ["extra"])
        self.assertEqual(delta["changed"], {"world": {"switch": 0}})
        self.assertTrue(self.c.accept(delta))
        self.assertIs(type(self.c.state["world"]["switch"]), int)
        self.assertEqual(self.c.state, final)
        self.assertFalse(self.c.accept(packet))
        self.assertFalse(self.c.needs_full)

    def test_drift_does_not_commit_or_drop_pending(self):
        cmd = self.c.queue(1, 7)
        self.assertTrue(self.h.receive(cmd))
        self.assertTrue(self.h.consume(2, lambda sample: True))
        packet = self.h.snapshot(2, image(4))
        packet["changed"]["movement"]["x"] = 90
        self.assertFalse(self.c.accept(packet))
        self.assertTrue(self.c.diverged)
        self.assertTrue(self.c.needs_full)
        self.assertIsNone(self.c.receipt())
        self.assertEqual(self.c.tick, 1)
        self.assertEqual(self.c.pending(), [cmd])
        self.assertEqual(self.c.state, image())
        self.assertFalse(self.c.accept(self.h.snapshot(3, image(6))))
        self.assertTrue(self.c.accept(self.h.snapshot(4, image(7), full=True)))
        self.assertFalse(self.c.diverged)
        self.assertEqual(self.c.pending(), [])
        self.assertEqual(self.c.predicted, {"x": 7})

    def test_incomplete_bad_ack_and_stale_scope(self):
        packet = self.h.snapshot(2, image(3), full=True)
        for i in range(5):
            other = wire(packet)
            other["scope"][i] += 1
            self.assertFalse(self.c.accept(other))
        self.assertFalse(self.c.needs_full)
        for bad in (dict(packet, changed={}), dict(packet, ack=1),
                    dict(packet, base=True), dict(packet, removed=["unknown"]),
                    dict(packet, changed={"movement": {"x": float("nan")}})):
            self.assertFalse(self.c.accept(bad))
            self.assertEqual(self.c.state, image())
        del packet["digest"]
        self.assertFalse(self.c.accept(packet))
        self.assertTrue(self.c.needs_full)
        with self.assertRaises(ValueError):
            self.h.snapshot(3, {"movement": {}})

    def test_reconnect_requires_fresh_baseline(self):
        old = self.c.queue(2)
        scope = Scope(1, 2, 1, 5, 2)
        host, client = HostStream(scope), ClientStream(scope, move)
        self.assertFalse(client.accept(self.first))
        with self.assertRaises(RuntimeError):
            client.queue(2)
        baseline = host.snapshot(8, image(99))
        self.assertEqual(baseline["base"], 0)
        self.assertTrue(client.accept(baseline))
        new = client.queue(1)
        self.assertFalse(host.receive(new))
        self.assertFalse(host.confirm(self.c.receipt()))
        self.assertFalse(host.confirm(dict(client.receipt(), digest="wrong")))
        self.assertTrue(host.confirm(client.receipt()))
        self.assertFalse(host.receive(old))
        self.assertTrue(host.receive(new))
        self.assertEqual(client.predicted, {"x": 99})

    def test_input_limits(self):
        for i in range(WINDOW):
            self.c.queue(i % 2)
        with self.assertRaises(BufferError):
            self.c.queue(0)
        cmd = self.c.pending()[0]
        for patch in ({"serial": WINDOW + 1}, {"serial": True}, {"buttons": 1024},
                      {"x": -128}, {"y": 128}, {"hp": 10}):
            self.assertFalse(self.h.receive(dict(cmd, **patch)))
        self.assertTrue(self.h.receive(cmd))
        cmd["buttons"] = 7
        self.assertTrue(self.h.consume(2, lambda row: row["buttons"] == 0))

    def test_missing_delta_base(self):
        # Lose downstream ACKs long enough for the client to evict tick 1.
        for tick in range(2, HISTORY + 2):
            self.assertTrue(self.c.accept(self.h.snapshot(tick, image(tick))))
        tick = HISTORY + 2
        self.assertFalse(self.c.accept(self.h.snapshot(tick, image(tick))))
        self.assertTrue(self.c.needs_full)
        full = self.h.snapshot(tick + 1, image(30), full=True)
        self.assertTrue(self.c.accept(full))
        self.assertTrue(self.h.confirm(self.c.receipt()))
        self.assertEqual(self.c.state, image(30))


if __name__ == "__main__":
    unittest.main()
