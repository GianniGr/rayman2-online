"""Offline parser fixtures only. The archived earned run is a negative control."""
import hashlib
import unittest
from pathlib import Path
from unittest.mock import patch

from net import checkpoints as cp
from qa import forest_lum as lum
from qa.controls_live import ROOT


OLD = ROOT/"buildlogs/evidence/learn30-gate-pq0bng2d"
PICKUP = "TAKEN_OR_DEAD Learn_30 97 34 Lums 2 1 3"
CREDIT = """YELLOW Learn_30 97 34 3 50 49
CONTACT Learn_30 97 34 1 2 1 1 0 1
TYPES 0 5 0 0 0 0
VAR 0 0 4 0 1 1
VAR 0 3 4 0 7 7
VAR 0 4 1 0 0 0
VAR 0 5 1 0 0 0
VAR 0 6 4 0 371 371
TYPES 3 5 5 0 1 2
VAR 3 43 1 0 50 49
VAR 3 45 1 128 0 1
KEYBIT 7 0 0 64"""


def parse(text=CREDIT, pickup=PICKUP):
    return lum.contact([line.split() for line in text.splitlines()], [pickup.split()])


def packed(magic, item=(34, 9, 21), word=64, ordinal=1, baseline=50):
    """Minimal checksummed structures for testing actor attribution in isolation."""
    data = cp.HEADER.pack(magic, b"Learn_30", 123, 1, 0, 1, 1) + cp.ENTRY.pack(*item)
    if magic == b"OSC7":
        data += bytes(12) + (46).to_bytes(4, "little")
        for i in range(45):
            data += cp.SCRIPT.pack(3, 5, 6, 42, 4, 21, 0x5084, 1, i+1,
                                   (word if i == 0 else 0).to_bytes(4, "little"))
        data += cp.SCRIPT.pack(3, 5, 6, 45, 1, 2, 0x5084, 1, 0, bytes([ordinal]))
    data += bytes([1, 3, 43, baseline, baseline-1])
    return data + cp.checksum(data).to_bytes(4, "little")


class ForestLum(unittest.TestCase):
    def test_scoped_contact_with_nonzero_idle_timer(self):
        self.assertEqual(parse(), (97, 371))
        for old, new in (("34 1 2 1", "34 1 1 1"), ("97 34 3", "98 34 3"), ("7 7", "8 8"),
                         ("371 371", "0 0"), ("371 371", "371 372"), ("43 1 0 50", "43 1 0 51"),
                         ("45 1 128 0 1", "45 1 128 1 2"), ("KEYBIT 7 0 0 64", "KEYBIT 7 0 64 64"),
                         ("\nKEYBIT 7 0 0 64", ""), ("YELLOW", "YELLOW\nYELLOW")):
            with self.subTest(old=old, new=new), self.assertRaises(RuntimeError):
                parse(CREDIT.replace(old, new))
        for suffix in ("1 1 3", "2 0 3", "2 1 1"):
            with self.subTest(suffix=suffix), self.assertRaises(RuntimeError):
                parse(pickup=PICKUP.replace("2 1 3", suffix))

    def test_four_peer_retirement_cannot_substitute_for_weight(self):
        world = b"WORLD 31 12 12 0 0 34,Lums,CHR_lums_basic,43,0,0,-104.39,216.284,2.77824"
        row = dict(tick=31, level="learn_30", credit=[1, 0, 1], flags=[2, 0, 1, 2, 0, 0, 0],
                   cells=[64]+[0]*44, world_sha256=[hashlib.sha256(world).hexdigest()]*4)
        parts = {b"WORLD": world.split()[2:], b"CREDIT": b"1 0 1".split(),
                 b"FLAGS": b"2 0 1 2 0 0 0".split(), b"CELLS": [b"64"]+[b"0"]*44}
        lum.sample(row, parts, True)
        for changed in (dict(credit=[1, 0, -1]), dict(cells=[0]*45), dict(flags=[2, 0, 0, 2, 0, 0, 0]),
                        dict(world_sha256=row["world_sha256"][:3]+["changed"])):
            with self.subTest(changed=changed), self.assertRaises(RuntimeError):
                lum.sample(dict(row, **changed), parts, True)
        with self.assertRaises(RuntimeError):
            lum.sample(row, {**parts, b"CREDIT": b"1 0 -1".split()}, True)
        live = world.replace(b",43,", b",46,")
        with self.assertRaisesRegex(RuntimeError, "retirement"):
            lum.sample(dict(row, world_sha256=[hashlib.sha256(live).hexdigest()]*4),
                       {**parts, b"WORLD": live.split()[2:]}, True)

    def test_valid_totals_cannot_hide_a_different_actor_or_counter(self):
        for magic in (b"OSC7", b"OSL2"):
            for change in ({}, dict(item=(23, 9, 21)), dict(item=(34, 9, 19)), dict(baseline=49)):
                raw = packed(magic, **change)
                if magic == b"OSC7":
                    self.assertTrue(cp.validate(b"CP2 Learn_30 123"+b" 0"*12+b"\n", raw, "Learn_30", 123))
                else:
                    self.assertTrue(cp.ledger_items(raw, "Learn_30", 123))
                if change:
                    with self.subTest(magic=magic, change=change), self.assertRaises(RuntimeError):
                        lum.award(raw, magic)
                else:
                    lum.award(raw, magic)

    def test_saved_ownership_and_ordinal(self):
        lum.ownership(packed(b"OSC7"), True)
        for change in (dict(word=0), dict(ordinal=0)):
            with self.assertRaises(RuntimeError):
                lum.ownership(packed(b"OSC7", **change), True)

    def test_no_diagnostic_or_unrelated_continuation(self):
        with self.assertRaisesRegex(RuntimeError, "Diagnostic"):
            lum.verify(Path("diagnostic-gate"))
        with patch.object(lum, "manifest", return_value=dict(source="gate", base=123)):
            with self.assertRaisesRegex(RuntimeError, "Different gate"):
                lum.verify_continuation(Path("other/exit"), Path("original/gate"), 123)

    @unittest.skipUnless((OLD/"frames.jsonl").exists(), "archived r15 control unavailable")
    def test_earned_r15_key_without_weight_fails(self):
        state = (OLD/"checkpoint-state.bin").read_bytes()
        lum.ownership(state, True)
        self.assertEqual(state[:4], b"OSC5")
        with self.assertRaisesRegex(RuntimeError, "weighted P2 contact"):
            lum.verify(OLD)


if __name__ == "__main__":
    unittest.main()
