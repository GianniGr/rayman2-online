"""Offline wipe and departure checks: python -B -m unittest net.test_permanent_unlocks."""
from pathlib import Path
import tempfile
import unittest

from . import checkpoints as cp
from .progress import Progress
from .test_progress import world_snapshot


DOORS = (1008, 1010, 1011, 1012)
UNLOCKS = (*DOORS, 1143)


class PermanentUnlocks(unittest.TestCase):
    def capture(self, pair, tick, keys):
        row = f"CP1 {pair.level} {tick} 1 2 3 4 5 6\n".encode()
        state = world_snapshot(pair.level, tick, keys=keys)
        self.assertTrue(cp.validate(row, state, pair.level, tick))
        pair.capture.write_bytes(row)
        pair.state.write_bytes(state)
        return state

    def test_only_observed_source_keys_count_and_puzzle_flags_can_clear(self):
        reversible = (957, 958, 962, 963, 994, 1023, 1133)
        for level, local in (("GLob_10", {1143}), ("nego_10", set(DOORS)),
                             ("Chase_10", set()), ("Earth_10", set()), ("Mapmonde", set())):
            with self.subTest(level=level), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                pair = cp.Checkpoints(root, level)
                slot = Progress(root / "visit.osc")
                # Include adjacent flags and the other literal Globox write.
                before = self.capture(pair, 10, (*reversible, 978, 1009, 1142, 1144))
                self.assertFalse(cp.local_awards(level, before))
                self.assertEqual(slot.save(root, level), 10)
                self.assertFalse(slot.earned.exists())
                observed = self.capture(pair, 20, UNLOCKS)
                self.assertEqual(cp.local_awards(level.upper(), observed), local)
                self.assertEqual(slot.save(root, level), 20)
                self.capture(pair, 30, local)
                self.assertEqual(slot.save(root, level), 30)

    def test_wipe_and_departure_cannot_drop_one_observed_unlock(self):
        for key in UNLOCKS:
            level = "GLob_10" if key == 1143 else "nego_10"
            target = "GLob_20" if key == 1143 else "Mapmonde"
            with self.subTest(key=key), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                pair = cp.Checkpoints(root, level)
                slot = Progress(root / "visit.osc")
                other = {840, 1095, 1112, *UNLOCKS} - {key}
                before = self.capture(pair, 10, other)
                self.assertEqual(slot.save(root, level), 10)
                earned = self.capture(pair, 20, other | {key})
                self.assertEqual(slot.save(root, level), 20)
                self.capture(pair, 30, other)
                self.assertIsNone(slot.save(root, level))

                slot.path.write_bytes(b"torn")
                self.assertEqual(slot.candidate(level, 19)[2], before)
                self.assertTrue(pair.prepare(31, fallback=slot))
                self.assertEqual(pair.state.read_bytes(), earned)
                pair.result.write_bytes(b"OK\n")
                self.assertTrue(pair.finish())
                pair.state.unlink()
                pair.outgoing.write_bytes(world_snapshot(target, 40, player=True, keys=other))
                with self.assertRaisesRegex(ValueError, "earned power"):
                    pair.change_map(target, 40, fallback=slot)
                valid = world_snapshot(target, 40, player=True, keys=other | {key})
                pair.outgoing.write_bytes(valid)
                self.assertEqual(pair.change_map(target, 40, fallback=slot), valid)

    def test_entry_only_unlocks_survive_wipe_on_another_map(self):
        # A scene may publish its first earned bit only in the exit transfer.
        level = "Learn_30"
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            pair = cp.Checkpoints(root, level)
            slot = Progress(root / "visit.osc")
            owned = {1095, 1115, *UNLOCKS}
            entry = world_snapshot(level, 1, player=True, keys=owned)
            pair.entry.write_bytes(entry)
            for tick, key in enumerate(sorted(owned), start=2):
                with self.subTest(key=key):
                    self.capture(pair, tick, owned - {key})
                    self.assertIsNone(slot.save(root, level))
            self.assertFalse(pair.prepare(15, fallback=slot))
            self.assertEqual(pair.entry.read_bytes(), entry)
            self.assertFalse(pair.restore.exists())
            self.capture(pair, 20, owned)
            self.assertEqual(slot.save(root, level), 20)

    def test_unvalidated_or_partial_world_never_creates_an_earned_copy(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            pair = cp.Checkpoints(root, "GLob_10")
            slot = Progress(root / "visit.osc")
            earned = self.capture(pair, 1, (1143,))
            pair.state.write_bytes(earned[:-1])
            self.assertIsNone(slot.save(root, pair.level))
            pair.state.write_bytes(world_snapshot(pair.level, 1, legacy=True))
            self.assertEqual(slot.save(root, pair.level), 1)
            self.assertFalse(slot.earned.exists())


if __name__ == "__main__":
    unittest.main()
