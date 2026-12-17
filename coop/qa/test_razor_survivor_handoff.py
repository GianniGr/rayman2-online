"""Read-only regressions. All corruptions are in-memory variants."""
from copy import copy
from io import BytesIO
import os
from pathlib import Path
import unittest

from qa import razor_survivor_handoff as hand


CAPTURE = Path(os.environ.get("RAZOR_HANDOFF_CAPTURE", Path(__file__).resolve().parents[1] /
                             "buildlogs/evidence/diagnostic-razor-ddv6qdi1"))


def variant(original, **changes):
    other = copy(original)
    vars(other).update(changes)
    return other


class Boundaries(unittest.TestCase):
    def test_p4_must_be_original_and_replay_its_own_heartbeat(self):
        def replay(data):
            stream = BytesIO(data)
            stream.name = "peer-4.log"
            return hand.Peer(stream, 4)

        greeting = [b"ID 4", *hand.live.HELLO, b"INPUTT 1 0 0 1", b"LEVEL 1 Rhop_10"]
        wire = b"\n".join(greeting)+b"\n"
        self.assertEqual(replay(wire).sent, {1: (0, 0)})
        for bad in (wire.replace(b"ID 4", b"ID 3"), wire.replace(b"1 2 3 4", b"1 2 3 5"),
                    wire.replace(b"1 0 0 1", b"1 32 0 1")):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                replay(bad)

    def test_scope_is_inclusive_and_never_resyncs(self):
        rows = ["REBOUND 99 20", "COMBAT Rhop_10 100 20", "IMPACT Rhop_10 101 20"]
        self.assertEqual(list(hand.prefix(rows, 100, 110)), rows[:2])
        for bad in (rows + rows[1:2], rows + ["COMBAT Rhop_10 111 20"]):
            with self.assertRaises(ValueError):
                list(hand.prefix(bad, 100, 110))


@unittest.skipUnless(CAPTURE.is_dir(), "set RAZOR_HANDOFF_CAPTURE to the original direct recording")
class SurvivorHandoff(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.r = hand.recording(CAPTURE)
        cls.report = hand.verify(cls.r)
        cls.m = cls.report["events"]

    def changed_frame(self, t, **fields):
        frames = self.r.frames.copy()
        frames[t] = frames[t]._replace(**fields)
        return variant(self.r, frames=frames)

    def test_recorded_handoff_and_strict_isolation_are_distinct(self):
        out = self.report
        self.assertEqual(out["original_seats"], [1, 2, 3, 4])
        self.assertEqual(out["peer_vehicle_rows"], [16433]*4)
        self.assertEqual(out["paired_ticks"], 30000)
        self.assertEqual(out["opening"]["launches"], [2, 2, 92, 0])
        self.assertEqual(out["opening"]["p4_fire_sequences"], [1718, 1719, 1727, 1728, 1729])
        self.assertEqual(out["opening"]["p4_applied_ticks"], 15)
        with self.assertRaisesRegex(ValueError, "incomplete four-seat opening"):
            hand.live.verify_isolation(self.r.visit, self.r.shots)
        self.assertEqual([(x["frame"], x["owner"]) for x in out["rebounds"]],
                         [(6977, 3), (7824, 3), (9318, 3)])
        self.assertEqual((out["survivor"]["returned"], out["survivor"]["support_seat"]), (10495, 2))
        self.assertEqual((out["movie"]["token"], self.m["play"], out["plan_advances"],
                          self.m["end"], self.m["reactivate"]), (2, 10497, 22, 18050, 18054))
        ride = out["steering"]
        self.assertEqual((ride["queued"], ride["installed"], ride["neutral"],
                          ride["directional_sample"], ride["checked_through"]),
                         (18054, 18055, 18059, 18077, 18114))
        self.assertEqual((ride["sequence"], ride["mask"]), (6070, 6))
        self.assertEqual(len(self.r.combat), 3)

    def test_p4_heading_and_native_pad_are_required(self):
        p4 = self.r.peers[3]
        for broken in (dict(opening={}), dict(sent={**p4.sent, 99999: (5049, hand.live.FIRE)})):
            peers = self.r.peers[:3]+[variant(p4, **broken)]
            with self.assertRaisesRegex(ValueError, "FIRE"):
                hand.opening(variant(self.r, peers=peers))
        keys = self.r.frames[5022].keys
        with self.assertRaisesRegex(ValueError, "guest pad"):
            hand.pads(self.changed_frame(5022, keys=keys[:3]+(0,)), self.m["start"])

    def test_each_rebound_and_lease_must_be_present(self):
        for t in (6977, 7824, 9318):
            logs = [x for x in self.r.impact if not x.startswith(f"REBOUND {t} ")]
            with self.subTest(t=t), self.assertRaisesRegex(ValueError, "REBOUND"):
                hand.returns(variant(self.r, impact=logs), hand.ri.timeline(self.r))
        wrong = [x.replace("20 3 3 140 139", "20 3 4 140 139") for x in self.r.impact]
        with self.assertRaisesRegex(ValueError, "REBOUND"):
            hand.returns(variant(self.r, impact=wrong), hand.ri.timeline(self.r))

    def test_no_in_window_debit_can_hide_behind_the_cut(self):
        bad = self.r.combat+["COMBAT Rhop_10 18114 20 Rhop 1 45 43 2 0 0"]
        with self.assertRaisesRegex(ValueError, "three P3 rebounds"):
            hand.returns(variant(self.r, combat=bad), hand.ri.timeline(self.r))

    def test_wrong_return_lease_or_survivor_point(self):
        rows = [s.replace("RAZOR_RETURN 10495 1 1 ", "RAZOR_RETURN 10495 1 4 ")
                for s in self.r.ledger]
        with self.assertRaisesRegex(ValueError, "owner or lease"):
            hand.identity(variant(self.r, ledger=rows))
        with self.assertRaisesRegex(ValueError, "safe survivor"):
            hand.identity(self.changed_frame(10495, xyz=(0., 0., 0.)))

    def test_cross_actor_order_and_closed_auto(self):
        visit = self.r.visit
        rows = visit["rows"].copy()
        i = next(i for i, (_, t, k) in enumerate(rows) if t == 18054 and k[1] == 24)
        rows[i-1], rows[i] = rows[i], rows[i-1]
        with self.assertRaisesRegex(ValueError, "cross-actor"):
            hand.window(dict(visit, rows=rows))
        tags = {line: tag for line, tag in visit["automatic"].items() if tag[1] != 51}
        with self.assertRaisesRegex(ValueError, "AUTO"):
            hand.window(dict(visit, automatic=tags))

    def test_paired_native_edge_required(self):
        edges = self.r.edges.copy()
        edges.pop(self.m["play"])
        with self.assertRaisesRegex(ValueError, "EDGE mismatch"):
            hand.native(variant(self.r, edges=edges), hand.ri.timeline(self.r))

    def test_movie_and_board_neutral_guest_hold(self):
        for t in (self.m["play"], self.m["end"], self.r.movie["board"]):
            with self.subTest(t=t), self.assertRaisesRegex(ValueError, "leaked input"):
                hand.suppression(self.changed_frame(t, samples=(1, 99)+(0,)*6), self.m["start"])
        keys = self.r.frames[18077].keys
        with self.assertRaisesRegex(ValueError, "staged guest"):
            hand.suppression(self.changed_frame(18077, keys=keys[:3]+(1,)), self.m["start"])

    def test_queue_is_not_installation(self):
        for field in (dict(vehicle=None), dict(shell=self.r.frames[18054].shell)):
            with self.assertRaisesRegex(ValueError, "unpaired #24"):
                hand.steering(self.changed_frame(18055, **field), self.m)
        ops = self.r.ops.copy()
        ops[18054, 24] = [op for op in ops[18054, 24] if op[1] != "eProc_SetMainActor"]
        with self.assertRaisesRegex(ValueError, "main queue"):
            hand.steering(variant(self.r, ops=ops), self.m)
        ops[18054, 24] = [op for op in self.r.ops[18054, 24] if op[1] != "eProc_SetHitPoints"]
        with self.assertRaisesRegex(ValueError, "mount dispatch"):
            hand.steering(variant(self.r, ops=ops), self.m)

    def test_mounted_motion_does_not_replace_native_steering(self):
        ops = self.r.ops.copy()
        ops[18077, 24] = [op for op in ops[18077, 24] if "RotatePersoAroundZ" not in op[1]]
        with self.assertRaisesRegex(ValueError, "bank/yaw"):
            hand.steering(variant(self.r, ops=ops), self.m)
        vehicle = self.r.frames[18077].vehicle.copy()
        vehicle[10:16] = self.r.frames[18076].vehicle[10:16]
        with self.assertRaisesRegex(ValueError, "basis"):
            hand.steering(self.changed_frame(18077, vehicle=vehicle), self.m)
