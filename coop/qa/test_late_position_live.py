"""Verify ownership, native position and independent motion without a game."""
from pathlib import Path
from types import SimpleNamespace
import tempfile
import unittest
from unittest.mock import AsyncMock

from qa.late_position_live import PositionPeer, audit


class PositionPeerTests(unittest.IsolatedAsyncioTestCase):
    async def test_ignore_unowned_placeholder_even_when_it_matches_p1(self):
        rows = []
        for t, active in ((1,1),(2,3)):
            rows.extend([f"ACTIVE {t} {active}", f"KEYS {t} 0 0 0 0 1 1 0 0",
                         f"STATE {t} 9 2 0 1 9 2 0", f"WORLD {t} 12 12 0 0"])
        peer = PositionPeer(SimpleNamespace(level="Water_10", receive=AsyncMock(side_effect=rows+[EOFError])))
        with self.assertRaises(EOFError):
            await peer.receive()
        self.assertEqual(len(peer.frames[1].xyz),1)
        self.assertEqual(len(peer.frames[2].xyz),2)


class LatePositionTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)

    def capture(self, mode="airborne", z=0, lease=2, marker="FLOOR", guest_walk=True):
        world, moves = [], []
        for t in range(1,151):
            joined = t >= 90
            x = min(8, t/8) if mode != "walking" else min(9, t/11.125)
            jump = mode == "airborne" and 79 <= t < 97
            walking = mode == "walking" and t <= 91
            y = int(guest_walk and t >= 119)
            # The unoccupied P2 placeholder always equals P1. Only consider
            # a real guest after the new owner has entered the simulation.
            second = f"8 {y} {z}" if joined else f"{x} 0 {2 if jump else 0}"
            world.extend([f"STATE {t} {x} 0 {2 if jump else 0} 1 {second}",
                          f"OWNERS {t} 1 {2 if joined else 0} 0 0", f"SCENE {t} 0",
                          f"LIFE {t} 0 0 0 0 0", f"WORLD {t} 12 12 0 0",
                          f"KEYS {t} {16 if jump else int(walking)} {4 if 110<=t<132 else 0} 0 0"])
            if joined:
                moves.append(f"MOVE1 {t} 2 {lease} Water_10 0 29439 0 767 1 1 8 {y} {z}")
        (self.folder/"a.world.log").write_text("\n".join(world))
        (self.folder/"a.movement.log").write_text("\n".join(moves))
        (self.folder/"a.life.log").write_text(f"JOINPLACE 90 2 2 {marker} 8 0 0\n")
        previous = 90/11.125 if mode=="walking" else 8
        report = dict(mode=mode, start=1, stand=78, joined=90, move=110, end=150,
                      first_pose=[(previous,0,2 if mode=="airborne" else 0),(8,0,z)],
                      require_marker=True)
        audit(self.folder, report)
        return report

    def test_grounded_standing_and_walking_use_preceding_host_pose(self):
        for mode in ("settled","walking"):
            result = self.capture(mode=mode, marker="CURRENT")
            self.assertEqual(result["error_distance"], 0)

    def test_airborne_uses_stand_and_rejects_suspended_guest(self):
        self.assertEqual(self.capture()["placement"], "FLOOR")
        with self.assertRaisesRegex(RuntimeError, "2.000 units"):
            self.capture(z=2)

    def test_wrong_lease_marker_and_frozen_guest_fail(self):
        for opts, expected in ((dict(lease=3), "joining lease"), (dict(marker="CURRENT"), "JOINPLACE"),
                               (dict(guest_walk=False), "independently")):
            with self.assertRaisesRegex(RuntimeError, expected):
                self.capture(**opts)
