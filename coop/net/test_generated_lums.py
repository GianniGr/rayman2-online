"""Offline binary fixtures: python -B -m unittest net.test_generated_lums."""
from collections import Counter
from pathlib import Path
import struct
import tempfile
import unittest

from . import checkpoints as cp
from . import generated_lums as gl
from .campaign import Campaign
from .host import recovery_report
from .progress import Progress


def tag(key):
    return 0x80000000 | key, 0xffffffff, 0x4d554c47


def fixture(magic, rows=(), keys=(), *, level="Learn_30", remaining=44, lums=None, cells=45, tick=90):
    player = magic == b"OSP2"
    weighted = magic in (b"OSC7", b"OSL2")
    weights = bytes(w for _, w in rows)
    if lums is None:
        lums = len(rows)
    yellow = sum(weights) if weighted else (0 if player else -1)
    data = cp.HEADER.pack(magic, level.encode(), tick, lums, 0, yellow, len(rows))
    data += b"".join(cp.ENTRY.pack(*item) for item, _ in rows)
    if player or magic in (b"OSC5", b"OSC7"):
        model = 0 if player else 2
        data += bytes(4 if player else 12) + struct.pack("<I", 7+cells)
        for index, kind in sorted(cp.WORLD_SCALARS):
            data += cp.SCRIPT.pack(3, model, model, index, 4 if kind == 5 else 1,
                                   kind, 0x5084, 1, 0, bytes(4))
        words = [0]*45
        for key in keys:
            words[(key-1)//32] |= 1 << ((key-1)%32)
        for i, word in enumerate(words[:cells], 1):
            data += cp.SCRIPT.pack(3, model, model, 42, 4, 21, 0x5084, 1, i,
                                   struct.pack("<I", word))
    if weighted:
        data += weights + bytes((3, 43, remaining+yellow, remaining))
    return data + struct.pack("<I", cp.checksum(data))


def owned(raw):
    if not cp.registered_world(raw):
        return None
    words = {s[-2]-1: int.from_bytes(s[-1], "little")
             for s in cp._world_scripts(raw) if s[3] == 42}
    return {k for k in gl.WORLD_KEYS if words[(k-1)//32] & 1 << ((k-1)%32)}


def valid(raw):
    level = cp.HEADER.unpack_from(raw)[1].rstrip(b"\0").decode()
    if raw.startswith(b"OSL"):
        return cp.ledger_items(raw, level, 90) is not None
    return cp.validate(f"CP1 {level} 90 1 2 3 4 5 6\n".encode(), raw, level, 90)


class GeneratedLums(unittest.TestCase):
    drops = ((tag(1), 5), (tag(12), 1))
    keys = {1, 2, 3, 4, 5, 12, 842, 843}

    def test_change_map_validates_before_replacing_scratch(self):
        with tempfile.TemporaryDirectory() as tmp:
            pair = cp.Checkpoints(Path(tmp), "Learn_30")
            raw = fixture(b"OSL2", self.drops)
            pair.departure.write_bytes(raw)
            for keys in (self.keys - {843}, self.keys - {3}, self.keys | {9}):
                pair.outgoing.write_bytes(fixture(b"OSP2", keys=keys, level="Learn_31"))
                with self.assertRaisesRegex(ValueError, "generated Lum"):
                    pair.change_map("Learn_31", 90)
                self.assertEqual(pair.departure.read_bytes(), raw)
                self.assertIsNone(pair.staged)
            pair.outgoing.write_bytes(fixture(b"OSP2", keys=self.keys, level="Learn_31"))
            pair.change_map("Learn_31", 90)
            pair.commit_departure()
            pair.outgoing.write_bytes(fixture(b"OSP2", keys=self.keys | {9}, level="Learn_30"))
            pair.change_map("Learn_30", 90)
            self.assertEqual(pair.revisit.read_bytes(), raw)

    def test_legacy_gate_ownership_survives_without_award(self):
        old = fixture(b"OSC5", keys={7, 1399})
        partial = fixture(b"OSC5", keys={1399})
        entry = fixture(b"OSP2", keys={7, 1399})
        self.assertFalse(cp.retains_progress("Learn_30", partial, entry))
        self.assertFalse(cp.retains_progress("Learn_30", partial, fixture(b"OSP2"), old))
        self.assertTrue(cp.retains_progress("Learn_30", old, entry, partial))
        self.assertFalse(cp.weighted_items(old))

    def test_interrupted_promotion_and_corrupt_committed_drop(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / "story.json"
            maps = ["Learn_30", "Learn_31"]
            game = Campaign(path, maps, start=maps[0])
            def visit(folder):
                work = root / folder
                work.mkdir()
                return cp.Checkpoints(work, game.level, campaign_path=path,
                                      campaign_id=game.campaign_id)
            pair = visit("start")
            raw = fixture(b"OSL2", self.drops)
            pair.departure.write_bytes(raw)
            pair.outgoing.write_bytes(fixture(b"OSP2", keys=self.keys, level=maps[1]))
            transfer = pair.change_map(maps[1], 90, require_world=True)
            game.advance(maps[1], prepare=Progress.prepare_transfer(transfer, checkpoints=pair))
            # Crash after the new campaign JSON became visible. Inspection must
            # validate the pending ledger without changing anything on disk.
            pending = pair.pending_ledger
            self.assertTrue(recovery_report(path, game)["pending_ledger"])
            self.assertTrue(pending.exists())
            resumed = visit("restart")
            self.assertFalse(pending.exists())
            self.assertEqual(cp.read_ledger(path, game.campaign_id, maps[0]), raw)
            self.assertFalse(recovery_report(path, game)["pending_ledger"])
            resumed.outgoing.write_bytes(fixture(b"OSP2", keys=self.keys, level=maps[0]))
            ledger, _ = cp.ledger_slot(path, game.campaign_id, maps[0])
            ledger.write_bytes(ledger.read_bytes()[:-1])
            with self.assertRaisesRegex(ValueError, "Invalid collectible ledger"):
                recovery_report(path, game)
            with self.assertRaisesRegex(ValueError, "Invalid collectible ledger"):
                resumed.change_map(maps[0], 90)
            self.assertTrue(resumed.outgoing.exists())
            self.assertEqual(resumed.level, maps[1])

    def test_primary_damage_after_drop_does_not_restore_only_the_cage(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            slot = Progress(root / "visit.osc")
            pair = cp.Checkpoints(root, "Learn_30")
            first = fixture(b"OSC5", keys={842, 843}, tick=88)
            collected = fixture(b"OSC7", self.drops, self.keys)
            for tick, state in ((88, first), (90, collected)):
                pair.capture.write_bytes(f"CP1 Learn_30 {tick} 1 2 3 4 5 6\n".encode())
                pair.state.write_bytes(state)
                self.assertEqual(slot.save(root, pair.level), tick)
            slot.path.write_bytes(b"torn")
            fresh = cp.Checkpoints(root / "fresh", pair.level)
            self.assertEqual(fresh.request_resume(Progress(slot.path)), 90)
            self.assertEqual(fresh.state.read_bytes(), collected)
            self.assertEqual(fresh.previous_state.read_bytes(), first)

    def test_replay_checks_each_five_even_without_a_retirement_receipt(self):
        # Morb_10 #78 can leave two five-Lums. Either may be outstanding,
        # but native I1 cannot safely regenerate a split group.
        first = set(range(671, 676))
        second = set(range(676, 681))
        for keys, expected in (({913}, True), ({913} | first, True),
                               ({913} | second, True), ({913} | first | second, True),
                               ({913, 671} | second, False), ({913, 675}, False),
                               ({913, 680} | first, False)):
            with self.subTest(keys=keys):
                entry = fixture(b"OSP2", keys=keys, level="Morb_10")
                state = fixture(b"OSC5", keys=keys, level="Morb_10")
                self.assertEqual(cp.valid_entry(entry, "Morb_10"), expected)
                self.assertEqual(valid(state), expected)
                self.assertFalse(cp.weighted_items(state))

    def test_native_table_and_every_gate_key(self):
        from world.cage_lum_profiles import declared
        rows = {(name, first, n, rescue) for name, *_, rescue, model, first, n in declared()}
        self.assertEqual(rows, {(name, *row) for name, sources in gl.GENERATORS.items()
                                for row in sources})
        self.assertEqual(len(rows), 63)
        weights = Counter()
        all_keys = set()
        for name, profile in gl.PROFILES.items():
            awards = []
            bits = set()
            for key, (weight, rescue) in sorted(profile.items()):
                awards.append((tag(key), weight))
                weights[weight] += 1
                block = set(range(key, key+weight))
                self.assertTrue(block <= gl.GATE_KEYS and not block & all_keys)
                all_keys.update(block)
                bits.update(block | {rescue})
            state = fixture(b"OSC7", awards, bits, level=name.upper(),
                            remaining=50-sum(w for _, w in awards))
            self.assertTrue(valid(state), name)
        self.assertEqual(weights, {1: 101, 5: 27})
        self.assertEqual(len(all_keys), 236)

    def test_mixed_and_repeat_visits(self):
        mixed = (((34, 9, 21), 1), *self.drops)
        state = fixture(b"OSC7", mixed, self.keys | {7}, remaining=43)
        first = fixture(b"OSL2", self.drops)
        later = fixture(b"OSL2", mixed, remaining=41)
        self.assertTrue(valid(state) and valid(first) and valid(later))
        self.assertEqual(cp.weighted_items(state), set(mixed))
        self.assertTrue(cp.retains_ledger(state, first))
        self.assertTrue(cp.retains_ledger(later, first))
        self.assertFalse(cp.retains_ledger(first, later))
        self.assertFalse(cp.retains_ledger(fixture(b"OSC5", keys=self.keys), first))
        entry = fixture(b"OSP2", keys=self.keys | {7, 9, 10, 1396}, level="Learn_31")
        self.assertTrue(cp.valid_entry(entry, "Learn_31", 90))
        for ledger in (first, later, later):
            gl.require_transfer("Learn_30", ledger, cp.weighted_items(ledger), owned(entry))
        gl.require_transfer("Learn_30", later, cp.weighted_items(later), owned(entry), departure=True)
        with self.assertRaises(ValueError):
            gl.require_transfer("Learn_30", first, cp.weighted_items(first), owned(entry), departure=True)
        with self.assertRaises(ValueError):
            gl.require_transfer("Learn_30", later, cp.weighted_items(later), owned(state))

    def test_no_inference_from_rescue_or_legacy_bits(self):
        old = fixture(b"OSC5", [((34, 9, 21), 0)], self.keys | {7, 1396})
        self.assertTrue(cp.validate(b"CP1 Learn_30 90 1 2 3 4 5 6\n", old, "Learn_30", 90))
        self.assertTrue(valid(old))
        self.assertFalse(cp.weighted_items(old))
        entry = fixture(b"OSP2", keys={7, 1396})
        self.assertTrue(cp.retains_progress("Learn_30", old, entry))
        lost = fixture(b"OSC5", keys=self.keys | {1396})
        self.assertFalse(cp.retains_progress("Learn_30", lost, entry))
        self.assertFalse(cp.retains_progress("Learn_30", lost, entry, old))
        self.assertTrue(valid(fixture(b"OSL1", [((34, 9, 21), 0)])))
        self.assertFalse(valid(fixture(b"OSL1", self.drops)))
        self.assertFalse(valid(fixture(b"OSC5", self.drops, self.keys)))
        self.assertFalse(valid(fixture(b"OSC7", self.drops, {842, 843})))
        self.assertFalse(valid(fixture(b"OSC7", self.drops, self.keys, cells=0)))
        self.assertFalse(valid(fixture(b"OSC7", self.drops, self.keys, cells=44)))
        self.assertFalse(valid(fixture(b"OSC7", self.drops, self.keys, remaining=43)))

    def test_missing_transfer_or_single_missing_bit(self):
        raw = fixture(b"OSL2", self.drops)
        for key in self.keys:
            missing = self.keys - {key}
            self.assertFalse(valid(fixture(b"OSC7", self.drops, missing)))
            with self.assertRaises(ValueError):
                gl.require_transfer("Learn_30", raw, cp.weighted_items(raw),
                                    owned(fixture(b"OSP2", keys=missing)))
        with self.assertRaises(ValueError):
            gl.require_transfer("Learn_30", raw, cp.weighted_items(raw), None)

    def test_bad_tags_and_weights_with_valid_checksums(self):
        for rows in (
            ((tag(1), 1),), ((tag(2), 5),), ((tag(842), 1),), ((tag(7), 1),),
            ((tag(12), 5),), ((tag(1), 5), (tag(12), 0)), self.drops[::-1],
            ((tag(12), 1),)*2, ((tag(1), 5), ((34, 9, 21), 1)),
            (((gl.TAG | 1, 9, 10), 5),), (((1, gl.FAMILY, gl.MODEL), 5),),
            (((65537, 9, 10), 1),), (((34, 9, 21), 1),)*2,
            (((gl.TAG | 12, gl.FAMILY, gl.MODEL+1), 1),),
        ):
            with self.subTest(rows=rows):
                self.assertFalse(valid(fixture(b"OSL2", rows, remaining=38)))
        self.assertFalse(valid(fixture(b"OSL2", self.drops, level="Learn_31")))
        self.assertFalse(valid(fixture(b"OSL2", self.drops, lums=1)))
        self.assertFalse(valid(fixture(b"OSL2", self.drops, remaining=45)))

    def test_cross_word_bundle_and_two_drops_from_one_cage(self):
        rows = ((tag(671), 5), (tag(676), 5))
        keys = set(range(671, 681)) | {913}
        self.assertTrue(valid(fixture(b"OSC7", rows, keys, remaining=40, level="Morb_10")))
        for k in (671, 672, 673, 680, 913):
            self.assertFalse(valid(fixture(b"OSC7", rows, keys-{k}, remaining=40, level="Morb_10")))
        self.assertTrue(valid(fixture(b"OSC7", rows[1:], keys, remaining=40, level="Morb_10")))


if __name__ == "__main__":
    unittest.main()
