"""Pair 9 pilot-11 wipe: use the original streams, mutate parsed fields only."""
import os
from pathlib import Path
import unittest

from qa import razor_damage as damage


ROOT = Path(os.environ.get("RAZOR_EVIDENCE", Path(__file__).resolve().parents[3]/"evidence"))


class ClimbDamage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.r = damage.load(ROOT/"diagnostic-razor-j3woyial")
        cls.report = damage.verify(cls.r)

    def reject(self, data, key, bad, reason):
        original = data[key]
        try:
            data[key] = bad
            with self.assertRaisesRegex(ValueError, reason):
                damage.verify(self.r)
        finally:
            data[key] = original

    def test_complete_accounting(self):
        a = self.report
        self.assertEqual((a["pilot"], a["budget"], a["native_input"], a["start"], a["wipe"]),
                         (11, 52000, True, 19270, 31961))
        self.assertEqual([(h["tick"], h["owner"], h["after"]) for h in a["rebounds"]],
                         [(6450, 3, 58), (9591, 3, 56), (11126, 3, 54)])
        self.assertEqual((a["pulses"], a["hand_writes"], a["falls"], a["beams"], a["remaining"]),
                         (50, 20, 10, 20, 5))
        self.assertEqual([x["tick"] for x in a["losses"]],
                         [20103, 20137, 20429, 21201, 21233, 21257, 22466, 22499, 22767,
                          23590, 23627, 23875, 24718, 24753, 25009, 25854, 25891, 26145,
                          26913, 26945, 26967, 28170, 28203, 28465, 29297, 29333, 29599,
                          30881, 30949, 30969])

    def test_delayed_fall_then_reallocated_slot(self):
        fall, first, last = self.report["losses"][-3:]
        self.assertEqual((fall["entry"], fall["tick"], fall["owner"], fall["after"]),
                         (30673, 30881, 0, 7))
        self.assertEqual(first["beam"]["serial"], 3604)
        self.assertEqual(last["beam"], dict(tick=30945, slot=34, serial=3630, release=30967,
                                            seq=10342, mask=32, source=30942))
        self.assertEqual(self.report["unread"], dict(write=30987, candidate=3659, closed=30969))
        self.assertEqual(self.report["other_launches"][-1]["seq"], 10350)

    def test_no_hidden_first_arena_damage_or_reset_substitution(self):
        self.reject(self.r.body, 14000, self.r.body[14000]._replace(hp=53, tracked=53), "first arena")
        self.reject(self.r.actions, 9591, [], "first arena")
        self.reject(self.r.actions, 19269, [], "first arena")

    def test_pilot_eleven_requires_native_sequence(self):
        self.reject(self.r.polls, 30945, self.r.polls[30968], "native pulse")
        self.reject(self.r.relay, 10350, self.r.relay[10342], "native pulse")

    def test_wait_cannot_hide_early_damage(self):
        self.reject(self.r.body, 30750, self.r.body[30750]._replace(hp=7), "unexplained HP")
        self.reject(self.r.ops, 30750, self.r.ops[30750][:-1]+[(1, "eCond_Lesser", 1)], "fall wait")

    def test_slot_reuse_does_not_transfer_beam_credit(self):
        i = next(i for i, row in enumerate(self.r.impact) if row.startswith("BEAM Rhop_10 30969 "))
        self.reject(self.r.impact, i, self.r.impact[i].replace("3630 30945", "3659 30968"),
                    "unlinked BEAM")

    def test_unread_mailbox_cannot_hide_extra_or_invalid_writes(self):
        rows = self.r.impact
        self.reject(rows, -1, rows[-1].replace("WRITE", "READ"), "mailbox")
        self.reject(rows, -1, rows[-1].replace("100 0 1", "100 1 1"), "mailbox")
        self.reject(vars(self.r), "impact", rows[:-1], "mailbox")
        self.reject(vars(self.r), "impact", rows[:-4], "mailbox")
        self.reject(vars(self.r), "impact", rows+rows[-4:], "mailbox")
        self.reject(vars(self.r), "impact", [s.replace("30987", "30986") for s in rows], "mailbox")
        self.reject(vars(self.r), "collider_ticks", self.r.collider_ticks | {30988}, "mailbox")

    def test_closed_window_cannot_be_reopened_or_healed(self):
        self.reject(self.r.edges, 30969, [], "EDGE")
        self.reject(self.r.world, 31961, self.r.world[31961]._replace(hp=6), "WORLD disagreement")
