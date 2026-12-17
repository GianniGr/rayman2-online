"""Offline binary generation, wipe, departure and entry tests for Morb_00."""
from pathlib import Path
import tempfile
import unittest

from net import checkpoints as cp
from net import generated_lums as gl
from net.progress import Progress
from net.test_generated_lums import fixture, valid


SOURCE = "Morb_00"
SPECIAL = (106, 9, 34)


def snapshot(keys=(), tick=90, level=SOURCE, magic=b"OSC5", **kw):
    return fixture(magic, keys=keys, level=level, tick=tick, **kw)


class SpecialLum(unittest.TestCase):
    def test_native_ownership_only_not_weight_or_rescue(self):
        state = snapshot({1014})
        self.assertTrue(valid(state))
        self.assertEqual(cp.local_awards("mOrb_00", state), {1014})
        self.assertFalse(cp.local_awards("Morb_10", state))
        self.assertFalse(cp.cage_receipts(SOURCE, state))
        self.assertFalse(cp.weighted_items(state))
        self.assertNotIn(1014, gl.GATE_KEYS)
        self.assertEqual(gl.remaining(697, {1014}), 50)
        self.assertEqual(cp.local_awards(SOURCE, snapshot({911, 1013, 1015})), {911})
        self.assertIsNone(cp.registered_awards(snapshot({1014}, cells=44)))
        self.assertFalse(valid(snapshot({1014}, cells=44)))
        old = snapshot(rows=((SPECIAL, 0),))
        self.assertFalse(cp.local_awards(SOURCE, old))  # retirement has no grant authority
        self.assertFalse(cp.retains_progress(SOURCE, old, snapshot(magic=b"OSP2"), state))

    def test_zero_weight_mixed_contact_and_no_departure_item(self):
        basic = (66, 9, 34)
        mixed = snapshot({1014, 694}, magic=b"OSC7", rows=((SPECIAL, 0), (basic, 1)), remaining=49)
        self.assertTrue(valid(mixed))
        self.assertEqual(cp.weighted_items(mixed), {(basic, 1)})
        for weight in (1, 5):
            forged = snapshot({1014}, magic=b"OSC7", rows=((SPECIAL, weight),))
            self.assertFalse(valid(forged))
        self.assertFalse(valid(snapshot(magic=b"OSC5", rows=(((106, 9, 33), 0),))))
        self.assertFalse(valid(snapshot(magic=b"OSL1", rows=((SPECIAL, 0),))))
        self.assertFalse(valid(snapshot(magic=b"OSL2", rows=((SPECIAL, 0), (basic, 1)))))

    def test_independent_entry_and_source_without_spreading_local_scope(self):
        keys = {911, 694, 1014, 1010}
        entry = snapshot(keys, magic=b"OSP2", level="Mapmonde")
        self.assertTrue(cp.valid_entry(entry, "Mapmonde"))
        for key in keys:
            reduced = snapshot(keys - {key}, level="Mapmonde")
            self.assertFalse(cp.retains_progress("Mapmonde", reduced, entry))
        self.assertTrue(cp.retains_progress("Mapmonde", snapshot(level="Mapmonde"),
                                            snapshot(level="Mapmonde", magic=b"OSP2"),
                                            snapshot({1014}, level="Mapmonde")))
        both = snapshot({911, 1014, 962, 963})
        first = snapshot(magic=b"OSP2")
        for keep in ({1014}, {911}, {1013, 1015, 911}):
            self.assertFalse(cp.retains_progress(SOURCE, snapshot(keep), first, both))
        self.assertTrue(cp.retains_progress(SOURCE, snapshot({911, 1014}), first, both))

    def test_earned_reserve_wipe_native_fallback_and_cold_transfer(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            pair = cp.Checkpoints(root, SOURCE)
            slot = Progress(root / "visit.osc")

            def save(tick, keys, expected):
                raw = snapshot(keys, tick)
                pair.capture.write_bytes(f"CP1 {SOURCE} {tick} 1 2 3 4 5 6\n".encode())
                pair.state.write_bytes(raw)
                self.assertEqual(slot.save(root, SOURCE), expected)
                return raw

            save(10, {911}, 10)
            earned = save(20, {911, 1014}, 20)
            save(30, {911}, None)
            save(31, {1014}, None)
            slot.path.write_bytes(b"torn")
            slot = Progress(slot.path)
            self.assertTrue(pair.prepare(32, fallback=slot))
            self.assertEqual(pair.state.read_bytes(), earned)
            self.assertFalse(pair.previous_state.exists())
            pair.result.write_bytes(b"OK\n")
            self.assertTrue(pair.finish())
            # Missing current scratch: the sealed slot alone must guard exit.
            pair.state.unlink()
            target = "Mapmonde"
            for keys in ({911}, {1014}):
                pair.outgoing.write_bytes(snapshot(keys, 40, target, b"OSP2"))
                with self.assertRaisesRegex(ValueError, "earned power"):
                    pair.change_map(target, 40, fallback=slot)
                self.assertEqual(pair.level, SOURCE)
            entry = snapshot({911, 1014}, 40, target, b"OSP2")
            pair.outgoing.write_bytes(entry)
            self.assertEqual(pair.change_map(target, 40, fallback=slot), entry)
            self.assertIsNone(pair.staged)
            self.assertEqual(pair.entry.read_bytes(), entry)
            pair.outgoing.write_bytes(snapshot({911}, 50, SOURCE, b"OSP2"))
            with self.assertRaisesRegex(ValueError, "earned power"):
                pair.change_map(SOURCE, 50)
            pair.outgoing.write_bytes(snapshot({911, 1014}, 50, SOURCE, b"OSP2"))
            pair.change_map(SOURCE, 50)
            self.assertEqual(cp.entry_awards(pair.entry, SOURCE), {911, 1014})
            self.assertFalse(pair.revisit.exists())
