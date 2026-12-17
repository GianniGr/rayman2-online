"""Run with python -B -m unittest test_rewards from world/."""
import unittest
from .rewards import Rewards


class LedgerTests(unittest.TestCase):
    def setUp(self):
        self.r = Rewards(["Trial_10", "Trial_20"])
        self.event = "TAKEN_OR_DEAD Trial_10 708 44 Lums 2 1 5"

    def test_strict_native_evidence(self):
        for line in (self.event[:-1] + "3", self.event.replace("2 1 5", "2 0 5"),
                     self.event.replace("708", "0"), self.event.replace("44", "0"),
                     self.event.replace("44", "65537"), self.event.replace("Lums", "Enemy"),
                     self.event.replace("2 1 5", "3 1 5"), self.event + " 1"):
            with self.subTest(line=line):
                self.assertFalse(self.r.record("Trial_10", line))
        self.assertFalse(self.r.record("Trial_20", self.event))
        self.assertFalse(self.r.view("Trial_10"))

    def test_each_configured_seat_and_shared_identity(self):
        for capacity in range(1, 5):
            for seat in range(1, 6):
                ledger = Rewards(self.r.maps, capacity=capacity)
                event = self.event.replace("2 1 5", "%d 1 5" % seat)
                self.assertEqual(ledger.record("Trial_10", event), seat <= capacity)
                if seat <= capacity:
                    self.assertFalse(ledger.record("Trial_10", event.replace(
                        "%d 1 5" % seat, "1 1 5")))
                    self.assertEqual(ledger.view("Trial_10"), ((44, "Lums"),))
        for invalid in (False, 0, 5, "2"):
            with self.assertRaises(ValueError):
                Rewards(self.r.maps, capacity=invalid)

    def test_both_players_cannot_double_claim(self):
        self.assertTrue(self.r.record("Trial_10", self.event + "\r\n"))
        self.assertFalse(self.r.record("Trial_10", self.event))
        self.assertFalse(self.r.record("Trial_10", self.event.replace("2 1 5", "1 1 5")))
        self.assertFalse(self.r.record("Trial_10", self.event.replace("Lums", "Cage")))
        self.assertEqual(self.r.view("Trial_10"), ((44, "Lums"),))

    def test_rollback_and_revisit(self):
        self.r.record("Trial_10", self.event)
        checkpoint = self.r.capture()
        other = self.event.replace("Trial_10", "Trial_20").replace("Lums", "Cage")
        self.assertTrue(self.r.record("Trial_20", other))
        self.assertEqual(self.r.view("Trial_20"), ((44, "Cage"),))
        self.r.restore(checkpoint)
        self.assertFalse(self.r.view("Trial_20"))
        self.assertTrue(self.r.record("Trial_20", other))
        self.assertFalse(self.r.record("Trial_10", self.event))
        late_join = Rewards(self.r.maps)
        late_join.restore(self.r.capture())
        self.assertEqual(late_join.view("Trial_10"), self.r.view("Trial_10"))
        self.assertEqual(late_join.view("Trial_20"), self.r.view("Trial_20"))

    def test_invalid_restore_does_not_mutate(self):
        self.r.record("Trial_10", self.event)
        checkpoint = self.r.capture()
        for raw in (b'[1,[["Trial_10",1,"Cage"],["Trial_10",1,"Lums"]]]',
                    b'[1,[["Trial_10",true,"Cage"]]]', b'[1,[["Unknown",1,"Lums"]]]',
                    b'[1,[["Trial_10",65537,"Lums"]]]', b'[false,[]]', b'[1,{}]',
                    b'[1,', b'null', b'\xff', b'x' * 1048577):
            with self.subTest(raw=raw[:64]):
                with self.assertRaises(ValueError):
                    self.r.restore(raw)
                self.assertEqual(self.r.capture(), checkpoint)


if __name__ == "__main__":
    unittest.main()
