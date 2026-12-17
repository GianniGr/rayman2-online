"""Offline fixtures: python -B -m unittest net.test_fixed_lums."""
from collections import Counter
import tempfile
import unittest

from . import checkpoints as cp
from . import fixed_lums as fl
from . import generated_lums as gl
from .test_generated_lums import fixture, tag, valid


LEARN = (((81, 9, 13), 1), ((23, 9, 19), 1), ((24, 9, 19), 1),
         ((47, 9, 19), 1), ((22, 9, 19), 1))
KEYS = frozenset(range(1396, 1401))


class FixedLums(unittest.TestCase):
    def test_all_actors_require_exact_identity_weight_and_every_key(self):
        counts = Counter()
        keys = set()
        for level, profile in fl.PROFILES.items():
            for actor, (first, weight) in profile.items():
                uid, family, model = actor
                block = set(range(first, first + weight))
                counts[weight] += 1
                keys.update(block)
                fl.require_owned(level.upper(), [(actor, weight)], block)
                for missing in block:
                    with self.assertRaisesRegex(ValueError, f"key {missing}$"):
                        fl.require_owned(level, [(actor, weight)], gl.GATE_KEYS - {missing})
                for bad in ((actor, 6 - weight), ((uid, family + 1, model), weight),
                            ((uid, family, model + 1), weight), ((65536, family, model), weight)):
                    with self.assertRaisesRegex(ValueError, "invalid fixed Lum"):
                        fl.require_owned(level, [bad], gl.GATE_KEYS)
        self.assertEqual(counts, {1: 608, 5: 33})
        self.assertEqual(len(keys), 763)

    def test_registered_empty_is_distinct_from_unregistered(self):
        ledger = fixture(b"OSL2", LEARN, level="Learn_10", remaining=0)
        self.assertTrue(valid(ledger))
        weighted = cp.weighted_items(ledger)
        for cells, keys in ((0, ()), (45, KEYS), (45, set()), (45, KEYS - {1396})):
            entry = fixture(b"OSP2", keys=keys, level="Mapmonde", cells=cells)
            self.assertTrue(cp.valid_entry(entry, "Mapmonde"))
            owned = cp.registered_awards(entry, gl.WORLD_KEYS)
            if cells and keys != KEYS:
                with self.assertRaisesRegex(ValueError, "World ownership"):
                    fl.require_owned("Learn_10", weighted, owned)
            else:
                fl.require_owned("Learn_10", weighted, owned)

    def test_legacy_unweighted_and_nonretail(self):
        for magic in (b"OSL1", b"OSC5"):
            raw = fixture(magic, LEARN, level="Learn_10")
            self.assertTrue(valid(raw))
            self.assertFalse(cp.weighted_items(raw))
        rows = (((22, 9, 19), 0), ((81, 9, 13), 1))
        raw = fixture(b"OSC7", rows, {1399}, level="Learn_10", remaining=4)
        self.assertTrue(valid(raw))
        fl.require_owned("Learn_10", cp.weighted_items(raw), {1399})
        fl.require_owned("Dynamic", [((44, 2, 9), 5)], set())
        fl.require_owned("Water_10", [((44, 2, 9), 1)], None)
        for level, actor in (("Morb_00", (106, 9, 34)), ("Mapmonde", (23, 9, 19)),
                             ("Rodeo_10", (17, 9, 16)), ("Learn_31", (34, 9, 21))):
            with self.assertRaisesRegex(ValueError, "invalid fixed Lum"):
                fl.require_owned(level, [(actor, 1)], gl.WORLD_KEYS | {1014})

    def test_mixed_tag_suffix_and_fixed_prefix(self):
        rows = (((34, 9, 21), 1), (tag(1), 5), (tag(12), 1))
        bits = {1, 2, 3, 4, 5, 7, 12, 842, 843}
        raw = fixture(b"OSC7", rows, bits, remaining=43)
        self.assertTrue(valid(raw))
        fl.require_owned("Learn_30", cp.weighted_items(raw), bits)
        with self.assertRaisesRegex(ValueError, "key 7"):
            fl.require_owned("Learn_30", cp.weighted_items(raw), bits - {7})
        self.assertFalse(valid(fixture(b"OSC7", rows, bits - {843}, remaining=43)))
        self.assertFalse(valid(fixture(b"OSC7", rows[::-1], bits, remaining=43)))


class Supervisor(unittest.TestCase):
    def test_learn10_primary_and_diagnostic_with_correct_checksum(self):
        def capture(keys, rows=LEARN):
            return fixture(b"OSC7", rows, keys, level="Learn_10", remaining=0)

        self.assertTrue(valid(capture(KEYS | {840})))
        self.assertFalse(valid(capture(KEYS - {1396} | {840, 841})))
        for actor, weight in (((81, 9, 19), 1), ((81, 8, 13), 1), ((81, 9, 13), 5),
                              ((80, 9, 13), 1)):
            rows = [(actor, weight)]
            self.assertFalse(valid(capture(KEYS, rows)))
            ledger = fixture(b"OSL2", rows, level="Learn_10", remaining=0)
            with self.assertRaisesRegex(ValueError, "invalid fixed Lum"):
                cp.require_cage_flags("Learn_10", ledger, capture(KEYS), departure=True)

    def test_cross_word_bundle_before_and_after_departure(self):
        # Ski_60 #56 covers 96..100 across two World cells.
        rows = [((56, 9, 22), 5)]
        keys = set(range(96, 101))
        ledger = fixture(b"OSL2", rows, level="Ski_60", remaining=45)
        self.assertTrue(valid(ledger))
        for key in keys:
            missing = keys - {key}
            self.assertFalse(valid(fixture(b"OSC7", rows, missing, level="Ski_60", remaining=45)))
            with self.assertRaisesRegex(ValueError, f"key {key}$"):
                cp.require_cage_flags("Ski_60", ledger, fixture(b"OSP2", keys=missing))
        self.assertTrue(valid(fixture(b"OSC7", rows, keys, level="Ski_60", remaining=45)))

    def test_committed_fixed_only_map_checked_on_later_exit(self):
        # Bast_09 is outside both the cage and generated tables.
        rows = [((14, 9, 12), 5)]
        keys = set(range(416, 421))
        with tempfile.TemporaryDirectory() as root:
            pair = cp.Checkpoints(root, "Bast_09")
            ledger = fixture(b"OSL2", rows, level=pair.level, remaining=45)
            pair.departure.write_bytes(ledger)
            pair.outgoing.write_bytes(fixture(b"OSP2", keys=keys - {418}, level="Bast_10"))
            with self.assertRaisesRegex(ValueError, "key 418"):
                pair.change_map("Bast_10", 90)
            self.assertEqual(pair.departure.read_bytes(), ledger)
            self.assertIsNone(pair.staged)
            pair.outgoing.write_bytes(fixture(b"OSP2", keys=keys, level="Bast_10"))
            pair.change_map("Bast_10", 90)
            pair.commit_departure()
            pair.entry.unlink()  # No incoming copy to enforce retains_progress.
            pair.outgoing.write_bytes(fixture(b"OSP2", keys=keys - {419}, level="Mapmonde"))
            with self.assertRaisesRegex(ValueError, "key 419"):
                pair.change_map("Mapmonde", 90)
            self.assertEqual(pair.level, "Bast_10")


if __name__ == "__main__":
    unittest.main()
