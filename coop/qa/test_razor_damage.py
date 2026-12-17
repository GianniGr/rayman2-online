"""Replay the two recorded direct wipes. Mutations touch parsed data only."""
from pathlib import Path
import os
import unittest

from qa import razor_damage as damage


ROOT = Path(os.environ.get("RAZOR_EVIDENCE", Path(__file__).resolve().parents[3]/"evidence"))


class Damage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.r = damage.load(ROOT/"diagnostic-razor-h____0r0")

    def reject(self, data, key, value, reason):
        old = data[key]
        try:
            data[key] = value
            with self.assertRaisesRegex(ValueError, reason):
                damage.verify(self.r)
        finally:
            data[key] = old

    def test_all_losses_and_last_pulses(self):
        report = damage.verify(self.r)
        self.assertEqual((report["start"], report["wipe"], report["remaining"]), (17944, 28908, 9))
        self.assertTrue(report["native_input"])
        self.assertEqual((report["pulses"], report["beams"], report["hand_writes"],
                          len(report["other_launches"])), (45, 18, 18, 9))
        losses = report["losses"]
        self.assertEqual([x["tick"] for x in losses],
                         [18785, 18817, 18839, 19957, 19991, 20285, 21138, 21173, 21433,
                          22181, 22219, 22515, 23366, 23401, 23663, 24409, 24445, 24745,
                          25517, 25549, 25571, 26705, 26741, 27033, 27881, 28177, 28199])
        falls = [x for x in losses if not x["owner"]]
        self.assertEqual(len(falls), 9)
        self.assertEqual(sum(f["receipt"] is not None for f in falls), 7)
        self.assertEqual(sum("hand" in h for f in falls for h in f["hand_context"]), 3)
        self.assertEqual((falls[-1]["entry"], falls[-1]["receipt"]), (27865, [0, 0]))
        self.assertEqual([h["shot"]["serial"] for h in falls[-1]["hand_context"]], [3139, 3143])
        self.assertEqual([(x["owner"], x["cursor"], x["before"], x["after"]) for x in losses[-3:]],
                         [(0, 128, 13, 11), (1, 100, 11, 10), (1, 100, 10, 9)])
        self.assertEqual(losses[-2]["beam"]["serial"], 3435)
        self.assertEqual(losses[-1]["beam"], dict(tick=28179, slot=35, serial=3464,
                         release=28197, seq=9424, mask=32, source=28176))
        self.assertEqual(report["other_launches"][-1]["serial"], 3492)

    def test_prior_capture_without_native_input_tracing(self):
        report = damage.verify(damage.load(ROOT/"diagnostic-razor-2ilagqb_"))
        self.assertFalse(report["native_input"])
        self.assertEqual((report["pulses"], report["beams"], report["falls"], report["remaining"]),
                         (60, 8, 12, 13))
        self.assertEqual(report["losses"][-1]["beam"]["serial"], 6220)

    def test_stale_peer_or_held_fire_is_not_a_pulse(self):
        self.reject(self.r.sent, 9424, (32, 28000), "fire edge")
        self.reject(self.r.world, 28178, self.r.world[28178]._replace(keys=32), "fire edge")

    def test_native_poll_must_match_sequence(self):
        self.reject(self.r.polls, 28179, self.r.polls[28155], "native pulse")
        self.reject(self.r.relay, 9424, self.r.relay[9416], "native pulse")

    def test_pilot_cannot_vanish_before_read(self):
        self.reject(self.r.world, 28198, self.r.world[28198]._replace(mounted=False), "direct beam")

    def test_wrong_projectile_or_retirement(self):
        self.reject(self.r.places, 3464, self.r.places[3492], "launch or origin")
        self.reject(self.r.retired, 3464, 28199, "pool lifetime")
        self.reject(self.r.pool_edges, (28179, 35), 2, "projectile edge")

    def test_later_pulse_cannot_explain_earlier_hit(self):
        row = self.r.impact[-1].replace("35 3464 28179", "34 3492 28202")
        self.reject(self.r.impact, -1, row, "unlinked BEAM")

    def test_reused_beam_or_lost_setter(self):
        row = self.r.impact[-1].replace("35 3464 28179", "31 3435 28155")
        self.reject(self.r.impact, -1, row, "BEAM disagrees")
        self.reject(self.r.impact, -3, self.r.impact[-3].replace("100 0 1", "100 0 0"), "unlinked BEAM")

    def test_no_beam_credit_from_a_raw_read(self):
        self.reject(self.r.impact, -1, self.r.impact[-2], "unverified contact")

    def test_unlatched_hand_and_fall_cannot_grant_P1_credit(self):
        i = next(i for i, row in enumerate(self.r.charge) if "27865 I9_R2" in row)
        self.reject(self.r.charge, i, self.r.charge[i][:-3]+"3139 3143", "hand receipt")
        self.reject(self.r.combat, -3, self.r.combat[-3][:-1]+"1", "unverified contact")

    def test_missing_native_action_or_wrong_operand(self):
        calls = self.r.ops[28199]
        self.reject(self.r.ops, 28199, [c for c in calls if c[1] != "eFunc_GetColliderType"],
                    "unverified contact")
        self.reject(self.r.actions[27881], 0, self.r.actions[27881][0]._replace(arg=1),
                    "SUBGET branch")
        self.reject(self.r.actions[28199], 0, self.r.actions[28199][0]._replace(cursor=128),
                    "SUBGET branch")

    def test_hidden_loss_or_late_heal(self):
        self.reject(self.r.actions, 28199, [], "unmatched loss")
        self.reject(self.r.body, 28201, self.r.body[28201]._replace(hp=8), "unexplained HP")
        self.reject(self.r.world, 28908, self.r.world[28908]._replace(hp=10), "WORLD disagreement")


if __name__ == "__main__":
    unittest.main()
