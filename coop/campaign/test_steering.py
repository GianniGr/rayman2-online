"""Offline synthetic controls for campaign.steering."""
import unittest

from .steering import audit


class Steering(unittest.TestCase):
    def setUp(self):
        self.rows = [(2, 10, ("Helic_30", 1, 0, 0, 0, 15, 22))]
        self.life = ["HOST_VIEW 10 2 2", "DEATH_VIEW 10 1 22 0", "DEATH_VIEW 10 1 22 5",
                     "DEATH_VIEW 10 1 22 103"]
        self.world = []
        for tick in range(10, 260):
            yaw = (65510 + tick) % 65536 + 1
            self.world.extend((f"LIFE {tick} 0 0", f"SCENE {tick} 0", f"OWNERS {tick} 1 2 0 0",
                               f"KEYS {tick} 0 18 0 0 1 {yaw} 0 0 0 131072 0 0",
                               f"STATE {tick} 0 0 0 1 {tick/10} 0 0", f"WORLD {tick} 0 12 0 0"))

    def test_follow_and_wraparound(self):
        result = audit(self.rows, self.life, self.world)
        self.assertTrue(result["passed"])
        self.assertLess(result["peak_turn_12"], 1)
        self.assertEqual(result["p2_follow_ticks"], 240)
        self.life[-1] = "DEATH_VIEW 11 1 22 127"
        self.assertTrue(audit(self.rows, self.life, self.world)["passed"])

    def test_camera_loss_or_late_guard(self):
        for life in [self.life[1:], self.life + ["HOST_VIEW 39 0 0"], self.life[:-1],
                     self.life[:-1] + ["DEATH_VIEW 200 1 22 127"]]:
            self.assertFalse(audit(self.rows, life, self.world)["passed"])

    def test_wrong_owner_and_missing_sample(self):
        for world in [self.world[:120]+self.world[126:],
                      [r.replace("OWNERS 30 1 2", "OWNERS 30 1 3") for r in self.world]]:
            with self.assertRaises(ValueError):
                audit(self.rows, self.life, world)

    def test_reversal_and_early_release(self):
        for key in ["KEYS 50 0 18 0 0 1 32767 0 0 0 131072 0 0", "KEYS 50 0 0"]:
            world = [key if r.startswith("KEYS 50 ") else r for r in self.world]
            self.assertFalse(audit(self.rows, self.life, world)["passed"])
